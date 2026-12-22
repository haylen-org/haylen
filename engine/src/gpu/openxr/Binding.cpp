#include "gpu/openxr/Binding.hpp"

namespace haylen::gpu::openxr {

DeviceRequirements::Version Binding::toVersion(XrVersion version) noexcept {
    return {.major = static_cast<int>(XR_VERSION_MAJOR(version)), .minor = static_cast<int>(XR_VERSION_MINOR(version))};
}

XrSession Binding::create(XrInstance instance, XrSystemId system, const void* binding) {
    const XrSessionCreateInfo info{.type = XR_TYPE_SESSION_CREATE_INFO, .next = binding, .createFlags = 0, .systemId = system};
    XrSession session = XR_NULL_HANDLE;
    Results::check(xrCreateSession(instance, &info, &session), "start a session on the GPU device of the app");
    return session;
}

} // namespace haylen::gpu::openxr
