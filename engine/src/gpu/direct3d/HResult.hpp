#pragma once

#include <windows.h>

#include <string>
#include <string_view>

namespace haylen::gpu::direct3d {

// Turns the results of the calls of Direct3D and DXGI into the sentences of the errors of the engine.
class HResult final {
  public:
    // Throws a `CallFailure` saying that the device could not do the action, such as "create the swapchain", when the result is a failure.
    static void check(HRESULT result, std::string_view action);

    // Refuses a video frame whose shared handle did not open, or throws a `CallFailure` when the reason of the removal of the device says that the GPU went away.
    static void checkShared(HRESULT result, HRESULT removal);

    // The reason a result names, such as "the GPU was removed", or its code where it names none of the common ones.
    [[nodiscard]] static std::string describe(HRESULT result);

    // Whether the result says that the GPU stopped working, after which the device is lost.
    [[nodiscard]] static bool isDeviceLoss(HRESULT result) noexcept;
};

} // namespace haylen::gpu::direct3d
