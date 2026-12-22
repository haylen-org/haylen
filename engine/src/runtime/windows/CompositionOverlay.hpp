#pragma once

#include <dcomp.h>
#include <windows.h>
#include <wrl/client.h>

#include <cstdint>
#include <memory>
#include <type_traits>

#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeOverlayProvider.hpp"

namespace haylen::platform::windows {

class ChildWindows;

// The overlay of a native view of a plugin with Direct3D, a child window of its own in the window of its output that lies right over the child of the view of its layer and shows a visual of DirectComposition, into whose content visual the device draws the GUIs over the view. The device owns the transform of the content visual, so the overlay places the visual that holds it. It lives on the frame thread.
class CompositionOverlay final : public NativeOverlayProvider {
  public:
    CompositionOverlay(ChildWindows& owner, Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> device, std::uint32_t shownOn, HWND parent);
    ~CompositionOverlay() override;

    CompositionOverlay(const CompositionOverlay&) = delete;
    CompositionOverlay& operator=(const CompositionOverlay&) = delete;

    void update(const NativeOverlayClient::Frame& frame) override;
    [[nodiscard]] GpuSurface getSurface() noexcept override;
    void release() noexcept override;

  private:
    ChildWindows& children;
    Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> composition;
    std::uint32_t output;
    HWND outputWindow;
    std::unique_ptr<std::remove_pointer_t<HWND>, decltype(&DestroyWindow)> window{nullptr, &DestroyWindow};
    Microsoft::WRL::ComPtr<IDCompositionTarget> target;
    Microsoft::WRL::ComPtr<IDCompositionVisual2> holder;
    Microsoft::WRL::ComPtr<IDCompositionVisual2> content;
    std::int32_t width = 1;
    std::int32_t height = 1;
    std::int32_t windowWidth = 1;
    std::int32_t windowHeight = 1;
};

} // namespace haylen::platform::windows
