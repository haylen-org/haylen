#include "gpu/openxr/OpenGlBinding.hpp"

#if defined(XR_USE_PLATFORM_WIN32)
#include <windows.h>

#include <unknwn.h>
#endif
#if defined(XR_USE_PLATFORM_XLIB)
#include <X11/Xlib.h>

#include <GL/glx.h>
#endif

#include <openxr/openxr_platform.h>

#include <stdexcept>
#include <string>

namespace haylen::gpu::openxr {

Api OpenGlBinding::getApi() const noexcept {
    return Api::OpenGl;
}

const char* OpenGlBinding::getExtension() const noexcept {
    return XR_KHR_OPENGL_ENABLE_EXTENSION_NAME;
}

// The context of the window exists before the device, which then checks its version against the oldest that the runtime takes.
DeviceRequest OpenGlBinding::require(XrInstance instance, XrSystemId system) {
    const auto getRequirements = load<PFN_xrGetOpenGLGraphicsRequirementsKHR>(instance, "xrGetOpenGLGraphicsRequirementsKHR");
    XrGraphicsRequirementsOpenGLKHR needs{.type = XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_KHR, .next = nullptr, .minApiVersionSupported = 0, .maxApiVersionSupported = 0};
    Results::check(getRequirements(instance, system, &needs), "tell the version of OpenGL that it takes");
    return {.owner = std::string(kOwner), .oldest = toVersion(needs.minApiVersionSupported)};
}

XrSession OpenGlBinding::createSession(XrInstance instance, XrSystemId system, const NativeHandles& handles, const void* next) {
#if defined(XR_USE_PLATFORM_WIN32)
    if (handles.windowing != Windowing::Wgl) {
        throw std::runtime_error("The OpenXR runtime of Windows binds only to the OpenGL contexts of WGL.");
    }

    const XrGraphicsBindingOpenGLWin32KHR binding{.type = XR_TYPE_GRAPHICS_BINDING_OPENGL_WIN32_KHR, .next = next, .hDC = toPointer<HDC>(handles.display), .hGLRC = toPointer<HGLRC>(handles.context)};
    return create(instance, system, &binding);
#elif defined(XR_USE_PLATFORM_XLIB)
    if (handles.windowing != Windowing::Glx) {
        throw std::runtime_error("The OpenXR runtime of Linux binds OpenGL only to the contexts of GLX on X11, and the context of this window runs on EGL, as every context on Wayland does. Start the app on Vulkan, or run it on X11 with the environment variable \"SDL_VIDEO_DRIVER\" set to \"x11\".");
    }

    if (handles.config == 0) {
        throw std::runtime_error("The X server did not tell the framebuffer configuration of the OpenGL context of the window, which the OpenXR runtime binds to. Start the app on Vulkan.");
    }

    const XrGraphicsBindingOpenGLXlibKHR binding{
        .type = XR_TYPE_GRAPHICS_BINDING_OPENGL_XLIB_KHR,
        .next = next,
        .xDisplay = toPointer<Display*>(handles.display),
        .visualid = static_cast<std::uint32_t>(handles.visual),
        .glxFBConfig = toPointer<GLXFBConfig>(handles.config),
        .glxDrawable = static_cast<GLXDrawable>(handles.drawable),
        .glxContext = toPointer<GLXContext>(handles.context),
    };
    return create(instance, system, &binding);
#endif
}

std::int64_t OpenGlBinding::toFormat(Device::PixelFormat format) const noexcept {
    constexpr std::int64_t kSrgb8Alpha8 = 0x8C43;
    constexpr std::int64_t kRgba16Float = 0x881A;
    switch (format) {
    case Device::PixelFormat::Rgba8Srgb:
        return kSrgb8Alpha8;
    case Device::PixelFormat::Rgba16Float:
        return kRgba16Float;
    default:
        return 0;
    }
}

std::vector<std::uint64_t> OpenGlBinding::readImages(XrSwapchain swapchain) {
    const std::vector<XrSwapchainImageOpenGLKHR> images = enumerate<XrSwapchainImageOpenGLKHR>(swapchain, XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR);
    std::vector<std::uint64_t> handles;
    handles.reserve(images.size());
    for (const XrSwapchainImageOpenGLKHR& image : images) {
        handles.push_back(image.image);
    }

    return handles;
}

} // namespace haylen::gpu::openxr
