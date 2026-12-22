#include "gpu/openxr/OpenGlEsBinding.hpp"

#include <EGL/egl.h>
#include <jni.h>

#include <openxr/openxr_platform.h>

#include <stdexcept>
#include <string>

namespace haylen::gpu::openxr {

Api OpenGlEsBinding::getApi() const noexcept {
    return Api::OpenGlEs;
}

const char* OpenGlEsBinding::getExtension() const noexcept {
    return XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME;
}

// The context of the activity exists before the device, which then checks its version against the oldest that the runtime takes.
DeviceRequirements OpenGlEsBinding::require(XrInstance instance, XrSystemId system) {
    const auto getRequirements = load<PFN_xrGetOpenGLESGraphicsRequirementsKHR>(instance, "xrGetOpenGLESGraphicsRequirementsKHR");
    XrGraphicsRequirementsOpenGLESKHR needs{.type = XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR, .next = nullptr, .minApiVersionSupported = 0, .maxApiVersionSupported = 0};
    Results::check(getRequirements(instance, system, &needs), "tell the version of OpenGL ES that it takes");
    return {.owner = std::string(kOwner), .oldest = toVersion(needs.minApiVersionSupported)};
}

XrSession OpenGlEsBinding::createSession(XrInstance instance, XrSystemId system, const NativeHandles& handles, const void* next) {
    if (handles.windowing != Windowing::Egl || handles.config == 0) {
        throw std::runtime_error("The OpenXR runtime of Android binds only to the OpenGL ES contexts of EGL whose configuration the activity tells.");
    }

    const XrGraphicsBindingOpenGLESAndroidKHR binding{
        .type = XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR,
        .next = next,
        .display = toPointer<EGLDisplay>(handles.display),
        .config = toPointer<EGLConfig>(handles.config),
        .context = toPointer<EGLContext>(handles.context),
    };
    return create(instance, system, &binding);
}

std::int64_t OpenGlEsBinding::toFormat(Device::PixelFormat format) const noexcept {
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

std::vector<std::uint64_t> OpenGlEsBinding::readImages(XrSwapchain swapchain) {
    const std::vector<XrSwapchainImageOpenGLESKHR> images = enumerate<XrSwapchainImageOpenGLESKHR>(swapchain, XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR);
    std::vector<std::uint64_t> handles;
    handles.reserve(images.size());
    for (const XrSwapchainImageOpenGLESKHR& image : images) {
        handles.push_back(image.image);
    }

    return handles;
}

} // namespace haylen::gpu::openxr
