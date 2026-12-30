#include "gpu/vulkan/Instance.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <stdexcept>
#include <vector>

#include "gpu/vulkan/Conversions.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu::vulkan {

std::once_flag Instance::loaderOpened;
VkResult Instance::loaderResult = VK_ERROR_INITIALIZATION_FAILED;

Instance::Instance(const Options& options, DeviceRequestList& requests) {
    openLoader();

    if (loaderResult != VK_SUCCESS) {
        throw std::runtime_error("Vulkan is not installed on this machine.");
    }

    std::uint32_t loaderVersion = VK_API_VERSION_1_0;
    if (vkEnumerateInstanceVersion != nullptr) {
        vkEnumerateInstanceVersion(&loaderVersion);
    }

    if (loaderVersion < VK_API_VERSION_1_1) {
        throw std::runtime_error("The Vulkan loader of this machine is older than Vulkan 1.1, which the Vulkan device needs.");
    }

    apiVersion = chooseApiVersion(loaderVersion, requests);

    std::uint32_t count = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> available(count);
    vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data());

    // The extensions of every surface the platform may hand over are on whenever the loader has them, so a device made offscreen takes a window later.
    std::vector<const char*> extensions;
    for (const char* name : {VK_KHR_SURFACE_EXTENSION_NAME, VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME, VK_EXT_DEBUG_UTILS_EXTENSION_NAME}) {
        if (hasExtension(available, name)) {
            extensions.push_back(name);
        }
    }

    // The extension of a kind of window needs the one of surfaces, which a driver without a display may lack.
    if (options.windowExtensions && hasExtension(available, VK_KHR_SURFACE_EXTENSION_NAME)) {
        for (const WindowExtension& extension : getWindowExtensions()) {
            if (hasExtension(available, extension.name)) {
                extensions.push_back(extension.name);
                windowKinds.push_back(extension.kind);
            }
        }
    }

    if (options.window) {
        requireWindow(*options.window);
    }

    debugUtils = hasExtension(available, VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    swapchainColorSpaces = hasExtension(available, VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);

    // The validation layers report only through the messenger of the debug utils, which turns their messages into errors of the engine log.
    const bool validating = options.validation && debugUtils && hasLayer(kValidationLayer);
    if (options.validation && !validating) {
        core::Log::warning("The Vulkan validation layers or the extension \"{}\" that reports their messages are not installed, so the Vulkan device runs without validation.", VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

    std::vector<const char*> layers;
    if (validating) {
        layers.push_back(kValidationLayer);
    }

    addRequested(requests, available, extensions, layers);
    const DeviceRequest::Vulkan* creator = requests.findVulkanCreator();

    const VkApplicationInfo application{.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pNext = nullptr, .pApplicationName = "Haylen", .applicationVersion = 0, .pEngineName = "Haylen", .engineVersion = 0, .apiVersion = apiVersion};
    const VkDebugUtilsMessengerCreateInfoEXT messengerInfo = describeMessenger();
    const VkInstanceCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = validating ? &messengerInfo : nullptr,
        .flags = 0,
        .pApplicationInfo = &application,
        .enabledLayerCount = static_cast<std::uint32_t>(layers.size()),
        .ppEnabledLayerNames = layers.data(),
        .enabledExtensionCount = static_cast<std::uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };
    const VkResult result = create(info, creator, handle);
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format("The Vulkan instance could not be created ({}).", Conversions::describe(result)));
    }

    volkLoadInstanceOnly(handle);

    if (!validating) {
        return;
    }

    const VkResult messengerResult = vkCreateDebugUtilsMessengerEXT(handle, &messengerInfo, nullptr, &messenger);
    if (messengerResult != VK_SUCCESS) {
        vkDestroyInstance(handle, nullptr);
        throw std::runtime_error(std::format("The Vulkan validation layers could not report to the engine log ({}).", Conversions::describe(messengerResult)));
    }
}

Instance::~Instance() {
    if (messenger != VK_NULL_HANDLE) {
        vkDestroyDebugUtilsMessengerEXT(handle, messenger, nullptr);
    }

    vkDestroyInstance(handle, nullptr);
}

void Instance::openLoader() {
    std::call_once(loaderOpened, [] { loaderResult = volkInitialize(); });
}

// The kinds of windows of the platform that the build compiles for.
std::span<const Instance::WindowExtension> Instance::getWindowExtensions() noexcept {
    static constexpr auto kExtensions = std::to_array<WindowExtension>({
#if defined(VK_USE_PLATFORM_WIN32_KHR)
        {.kind = SurfaceKind::Win32, .name = VK_KHR_WIN32_SURFACE_EXTENSION_NAME, .window = "a window of Windows"},
#endif
#if defined(VK_USE_PLATFORM_XLIB_KHR)
        {.kind = SurfaceKind::Xlib, .name = VK_KHR_XLIB_SURFACE_EXTENSION_NAME, .window = "a window of X11"},
#endif
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
        {.kind = SurfaceKind::Wayland, .name = VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME, .window = "a window of Wayland"},
#endif
#if defined(VK_USE_PLATFORM_ANDROID_KHR)
        {.kind = SurfaceKind::Android, .name = VK_KHR_ANDROID_SURFACE_EXTENSION_NAME, .window = "a window of Android"},
#endif
    });
    return kExtensions;
}

// The functions of an extension that the instance did not turn on are null, so every surface asks here before its function runs.
void Instance::requireWindow(SurfaceKind kind) const {
    const std::span<const WindowExtension> known = getWindowExtensions();
    const auto extension = std::ranges::find(known, kind, &WindowExtension::kind);
    if (extension == known.end()) {
        throw std::runtime_error("The Vulkan device cannot draw into a window of this kind.");
    }

    if (std::ranges::find(windowKinds, kind) == windowKinds.end()) {
        throw std::runtime_error(std::format("The Vulkan driver of this machine cannot draw into {}, since it lacks the extension \"{}\".", extension->window, extension->name));
    }
}

// The device runs up to Vulkan 1.3, and a request that takes a newer version than the loader offers is refused.
std::uint32_t Instance::chooseApiVersion(std::uint32_t loaderVersion, DeviceRequestList& requests) {
    const std::uint32_t chosen = std::min<std::uint32_t>(loaderVersion, VK_API_VERSION_1_3);
    const DeviceRequest::Version reached{.major = static_cast<int>(VK_API_VERSION_MAJOR(chosen)), .minor = static_cast<int>(VK_API_VERSION_MINOR(chosen))};
    requests.requireVersion(reached, "Vulkan");
    return chosen;
}

// A request whose extensions or layers the loader lacks is refused as a whole, so an optional one adds none of them.
void Instance::addRequested(DeviceRequestList& requests, std::span<const VkExtensionProperties> available, std::vector<const char*>& extensions, std::vector<const char*>& layers) {
    for (std::size_t index = 0; index < requests.size(); ++index) {
        const DeviceRequest& request = requests.get(index);
        if (!requests.isActive(index) || !request.vulkan) {
            continue;
        }

        const auto missingExtension = std::ranges::find_if(request.vulkan->instanceExtensions, [available](const std::string& name) { return !hasExtension(available, name.c_str()); });
        if (missingExtension != request.vulkan->instanceExtensions.end()) {
            requests.refuse(index, std::format("{} needs the extension \"{}\" of the Vulkan instance, which the Vulkan loader of this machine does not offer.", request.owner, *missingExtension));
            continue;
        }

        const auto missingLayer = std::ranges::find_if(request.vulkan->layers, [](const std::string& name) { return !hasLayer(name.c_str()); });
        if (missingLayer != request.vulkan->layers.end()) {
            requests.refuse(index, std::format("{} needs the layer \"{}\" of Vulkan, which this machine does not have.", request.owner, *missingLayer));
            continue;
        }

        for (const std::string& name : request.vulkan->instanceExtensions) {
            addName(extensions, name.c_str());
        }

        for (const std::string& name : request.vulkan->layers) {
            addName(layers, name.c_str());
        }
    }
}

void Instance::addName(std::vector<const char*>& names, const char* name) {
    if (std::ranges::none_of(names, [name](const char* added) { return std::strcmp(added, name) == 0; })) {
        names.push_back(name);
    }
}

VkResult Instance::create(const VkInstanceCreateInfo& info, const DeviceRequest::Vulkan* creator, VkInstance& made) {
    if (creator == nullptr || !creator->createInstance) {
        return vkCreateInstance(&info, nullptr, &made);
    }

    void* instance = nullptr;
    const std::int32_t result = creator->createInstance(&info, reinterpret_cast<DeviceRequest::Vulkan::Function>(vkGetInstanceProcAddr), &instance);
    made = static_cast<VkInstance>(instance);
    return static_cast<VkResult>(result);
}

bool Instance::hasExtension(std::span<const VkExtensionProperties> available, const char* name) {
    return std::ranges::any_of(available, [name](const VkExtensionProperties& extension) { return std::strcmp(extension.extensionName, name) == 0; });
}

bool Instance::hasLayer(const char* name) {
    std::uint32_t count = 0;
    vkEnumerateInstanceLayerProperties(&count, nullptr);
    std::vector<VkLayerProperties> layers(count);
    vkEnumerateInstanceLayerProperties(&count, layers.data());
    return std::ranges::any_of(layers, [name](const VkLayerProperties& layer) { return std::strcmp(layer.layerName, name) == 0; });
}

VkDebugUtilsMessengerCreateInfoEXT Instance::describeMessenger() noexcept {
    return {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .pNext = nullptr,
        .flags = 0,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = &Instance::report,
        .pUserData = nullptr,
    };
}

// Errors and the warnings of the validation of calls break the rules of Vulkan, so they are errors of the engine, which fail the tests, while the other warnings only advise.
VKAPI_ATTR VkBool32 VKAPI_CALL Instance::report(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types, const VkDebugUtilsMessengerCallbackDataEXT* data, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, VK_FALSE, [&]() -> VkBool32 {
        const bool error = (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0 || (types & VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT) != 0;
        if (error) {
            core::Log::error("The Vulkan validation layers report: {}", data->pMessage);
        } else {
            core::Log::warning("The Vulkan validation layers advise: {}", data->pMessage);
        }

        return VK_FALSE;
    });
    // clang-format on
}

VkSurfaceKHR Instance::createSurface(const Surface& surface) const {
    VkSurfaceKHR made = VK_NULL_HANDLE;
    const VkResult result = tryCreateSurface(surface, made);
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format("The Vulkan device could not make the surface of the window ({}).", Conversions::describe(result)));
    }

    return made;
}

VkResult Instance::tryCreateSurface(const Surface& surface, VkSurfaceKHR& made) const {
    requireWindow(surface.kind);

    switch (surface.kind) {
#if defined(VK_USE_PLATFORM_WIN32_KHR)
    case SurfaceKind::Win32: {
        const VkWin32SurfaceCreateInfoKHR info{.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR, .pNext = nullptr, .flags = 0, .hinstance = static_cast<HINSTANCE>(surface.display), .hwnd = static_cast<HWND>(surface.window)};
        return vkCreateWin32SurfaceKHR(handle, &info, nullptr, &made);
    }
#endif
#if defined(VK_USE_PLATFORM_XLIB_KHR)
    case SurfaceKind::Xlib: {
        const VkXlibSurfaceCreateInfoKHR info{.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR, .pNext = nullptr, .flags = 0, .dpy = static_cast<Display*>(surface.display), .window = static_cast<Window>(reinterpret_cast<std::uintptr_t>(surface.window))};
        return vkCreateXlibSurfaceKHR(handle, &info, nullptr, &made);
    }
#endif
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
    case SurfaceKind::Wayland: {
        const VkWaylandSurfaceCreateInfoKHR info{.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR, .pNext = nullptr, .flags = 0, .display = static_cast<wl_display*>(surface.display), .surface = static_cast<wl_surface*>(surface.window)};
        return vkCreateWaylandSurfaceKHR(handle, &info, nullptr, &made);
    }
#endif
#if defined(VK_USE_PLATFORM_ANDROID_KHR)
    case SurfaceKind::Android: {
        const VkAndroidSurfaceCreateInfoKHR info{.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR, .pNext = nullptr, .flags = 0, .window = static_cast<ANativeWindow*>(surface.window)};
        return vkCreateAndroidSurfaceKHR(handle, &info, nullptr, &made);
    }
#endif
    default:
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
}

} // namespace haylen::gpu::vulkan
