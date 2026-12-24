#include "runtime/openxr/Instance.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/openxr/Results.hpp"
#include "haylen/core/Log.hpp"
#include "runtime/openxr/Conversions.hpp"

namespace haylen::platform::openxr {

Instance::Instance(const Platform& platform, const App& app, std::span<const char* const> graphics, std::span<const char* const> graphicsOptional) : appName(app.name) {
    if (platform.initializeLoader) {
        platform.initializeLoader();
    }

    const std::vector<std::string> offered = listOffered();
    const auto isOffered = [&offered](std::string_view name) { return std::ranges::find(offered, name) != offered.end(); };
    std::vector<const char*> enabled;
    for (const char* extension : graphics) {
        if (isOffered(extension)) {
            enabled.push_back(extension);
        }
    }

    if (enabled.empty()) {
        throw std::runtime_error("The active OpenXR runtime of this machine binds none of the graphics APIs that the app draws through.");
    }

    for (const std::string& extension : platform.extensions) {
        if (!isOffered(extension)) {
            throw std::runtime_error("The active OpenXR runtime of this machine does not offer the extension \"" + extension + "\", which this platform needs.");
        }

        enabled.push_back(extension.c_str());
    }

    for (const std::string_view extension : kOptional) {
        if (isOffered(extension)) {
            enabled.push_back(extension.data());
        }
    }

    for (const char* extension : graphicsOptional) {
        if (isOffered(extension)) {
            enabled.push_back(extension);
        }
    }

    for (const std::string& extension : app.extensions) {
        if (!isOffered(extension)) {
            core::Log::warning("The active OpenXR runtime does not offer the extension \"{}\" that \"xr.openXrExtensions\" of \"haylen.json\" names, so the app runs without it.", extension);
            continue;
        }

        if (std::ranges::find_if(enabled, [&extension](const char* name) { return extension == name; }) == enabled.end()) {
            enabled.push_back(extension.c_str());
        }
    }

    instance = Handle<XrInstance, &xrDestroyInstance>(create(platform, app, enabled));
    extensions.assign(enabled.begin(), enabled.end());

    XrInstanceProperties properties{.type = XR_TYPE_INSTANCE_PROPERTIES, .next = nullptr, .runtimeVersion = 0, .runtimeName = {}};
    gpu::openxr::Results::check(xrGetInstanceProperties(instance.get(), &properties), "describe itself");
    runtimeName = properties.runtimeName;
}

std::vector<std::string> Instance::listOffered() {
    std::uint32_t count = 0;
    const XrResult counted = xrEnumerateInstanceExtensionProperties(nullptr, 0, &count, nullptr);
    if (counted == XR_ERROR_RUNTIME_UNAVAILABLE || counted == XR_ERROR_RUNTIME_FAILURE) {
        throw std::runtime_error("No OpenXR runtime is active on this machine. Install the software of the headset and make it the active OpenXR runtime.");
    }

    gpu::openxr::Results::check(counted, "list its extensions");
    std::vector<XrExtensionProperties> properties(count, XrExtensionProperties{.type = XR_TYPE_EXTENSION_PROPERTIES, .next = nullptr, .extensionName = {}, .extensionVersion = 0});
    gpu::openxr::Results::check(xrEnumerateInstanceExtensionProperties(nullptr, count, &count, properties.data()), "list its extensions");
    std::vector<std::string> names;
    names.reserve(count);
    for (const XrExtensionProperties& property : properties) {
        names.emplace_back(property.extensionName);
    }

    return names;
}

XrInstance Instance::create(const Platform& platform, const App& app, const std::vector<const char*>& enabled) {
    XrApplicationInfo application{.applicationName = {}, .applicationVersion = app.build, .engineName = {}, .engineVersion = 0, .apiVersion = XR_API_VERSION_1_0};
    Conversions::copyText(app.name, application.applicationName);
    Conversions::copyText("Haylen", application.engineName);

    const XrInstanceCreateInfo info{
        .type = XR_TYPE_INSTANCE_CREATE_INFO,
        .next = platform.describe ? platform.describe() : nullptr,
        .createFlags = 0,
        .applicationInfo = application,
        .enabledApiLayerCount = 0,
        .enabledApiLayerNames = nullptr,
        .enabledExtensionCount = static_cast<std::uint32_t>(enabled.size()),
        .enabledExtensionNames = enabled.data(),
    };
    XrInstance made = XR_NULL_HANDLE;
    const XrResult result = xrCreateInstance(&info, &made);
    if (result == XR_ERROR_RUNTIME_UNAVAILABLE || result == XR_ERROR_RUNTIME_FAILURE) {
        throw std::runtime_error("No OpenXR runtime is active on this machine. Install the software of the headset and make it the active OpenXR runtime.");
    }

    gpu::openxr::Results::check(result, "start its instance");
    return made;
}

bool Instance::hasExtension(std::string_view name) const noexcept {
    return std::ranges::find(extensions, name) != extensions.end();
}

std::optional<XrSystemId> Instance::findSystem() const {
    const XrSystemGetInfo info{.type = XR_TYPE_SYSTEM_GET_INFO, .next = nullptr, .formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY};
    XrSystemId system = XR_NULL_SYSTEM_ID;
    const XrResult result = xrGetSystem(instance.get(), &info, &system);
    if (result == XR_ERROR_FORM_FACTOR_UNAVAILABLE) {
        return std::nullopt;
    }

    gpu::openxr::Results::check(result, "find its headset");
    return system;
}

std::vector<XrEnvironmentBlendMode> Instance::listBlendModes(XrSystemId system) const {
    std::uint32_t count = 0;
    gpu::openxr::Results::check(xrEnumerateEnvironmentBlendModes(instance.get(), system, kViews, 0, &count, nullptr), "list the blend modes of its headset");
    std::vector<XrEnvironmentBlendMode> modes(count);
    gpu::openxr::Results::check(xrEnumerateEnvironmentBlendModes(instance.get(), system, kViews, count, &count, modes.data()), "list the blend modes of its headset");
    std::erase_if(modes, [](XrEnvironmentBlendMode mode) { return !Conversions::toBlendMode(mode).has_value(); });
    return modes;
}

std::string Instance::toText(XrPath path) const {
    std::uint32_t length = 0;
    gpu::openxr::Results::check(xrPathToString(instance.get(), path, 0, &length, nullptr), "read a path");
    std::string text(length, '\0');
    gpu::openxr::Results::check(xrPathToString(instance.get(), path, length, &length, text.data()), "read a path");
    text.resize(length > 0 ? length - 1 : 0);
    return text;
}

XrPath Instance::toPath(std::string_view text) const {
    const std::string terminated(text);
    XrPath path = XR_NULL_PATH;
    gpu::openxr::Results::check(xrStringToPath(instance.get(), terminated.c_str(), &path), "make a path");
    return path;
}

} // namespace haylen::platform::openxr
