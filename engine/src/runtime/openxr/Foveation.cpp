#include "runtime/openxr/Foveation.hpp"

#include <cmath>

#include "gpu/openxr/Results.hpp"

namespace haylen::platform::openxr {

bool Foveation::isOffered(const Instance& instance, const gpu::openxr::Binding& binding, bool foveatedImages) noexcept {
    const bool extensions = instance.hasExtension(XR_FB_FOVEATION_EXTENSION_NAME) && instance.hasExtension(XR_FB_FOVEATION_CONFIGURATION_EXTENSION_NAME) && instance.hasExtension(XR_FB_SWAPCHAIN_UPDATE_STATE_EXTENSION_NAME);
    if (!extensions) {
        return false;
    }

    if (binding.getApi() == gpu::Api::OpenGlEs) {
        return true;
    }

    const char* maps = binding.getFoveationExtension();
    return maps != nullptr && foveatedImages && instance.hasExtension(maps);
}

bool Foveation::hasMaps(const gpu::openxr::Binding& binding) noexcept {
    return binding.getFoveationExtension() != nullptr;
}

Foveation::Foveation(const Instance& instance, XrSession owner) : session(owner) {
    gpu::openxr::Results::check(xrGetInstanceProcAddr(instance.get(), "xrCreateFoveationProfileFB", reinterpret_cast<PFN_xrVoidFunction*>(&createProfile)), "find the functions of its foveation");
    gpu::openxr::Results::check(xrGetInstanceProcAddr(instance.get(), "xrDestroyFoveationProfileFB", reinterpret_cast<PFN_xrVoidFunction*>(&destroyProfile)), "find the functions of its foveation");
    gpu::openxr::Results::check(xrGetInstanceProcAddr(instance.get(), "xrUpdateSwapchainFB", reinterpret_cast<PFN_xrVoidFunction*>(&updateSwapchain)), "find the functions of its foveation");
}

// A profile of the runtime holds the level, which each swapchain takes once, so the profile goes right after.
void Foveation::apply(float value, std::span<const XrSwapchain> swapchains) {
    const int stepped = static_cast<int>(std::lround(value * kLevels));
    XrFoveationLevelProfileCreateInfoFB levelInfo{.type = XR_TYPE_FOVEATION_LEVEL_PROFILE_CREATE_INFO_FB, .next = nullptr, .level = static_cast<XrFoveationLevelFB>(stepped), .verticalOffset = 0.0F, .dynamic = XR_FOVEATION_DYNAMIC_DISABLED_FB};
    const XrFoveationProfileCreateInfoFB profileInfo{.type = XR_TYPE_FOVEATION_PROFILE_CREATE_INFO_FB, .next = &levelInfo};
    XrFoveationProfileFB profile = XR_NULL_HANDLE;
    gpu::openxr::Results::check(createProfile(session, &profileInfo, &profile), "make a profile of its foveation");

    XrResult result = XR_SUCCESS;
    for (const XrSwapchain swapchain : swapchains) {
        const XrSwapchainStateFoveationFB state{.type = XR_TYPE_SWAPCHAIN_STATE_FOVEATION_FB, .next = nullptr, .flags = 0, .profile = profile};
        result = updateSwapchain(swapchain, reinterpret_cast<const XrSwapchainStateBaseHeaderFB*>(&state));
        if (XR_FAILED(result)) {
            break;
        }
    }

    destroyProfile(profile);
    gpu::openxr::Results::check(result, "foveate the views");
    level = stepped;
}

} // namespace haylen::platform::openxr
