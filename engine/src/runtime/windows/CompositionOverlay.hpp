#pragma once

#include <dcomp.h>
#include <wrl/client.h>

#include <cstdint>

#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeOverlayProvider.hpp"

namespace haylen::platform::windows {

class ChildWindows;

// The overlay of a native view of a plugin with Direct3D, a visual of DirectComposition over the child windows of the window of the app, into whose content visual the device draws the GUIs over the view. The device owns the transform of the content visual, so the overlay places the visual that holds it. It lives on the frame thread.
class CompositionOverlay final : public NativeOverlayProvider {
  public:
    CompositionOverlay(ChildWindows& owner, Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> device, Microsoft::WRL::ComPtr<IDCompositionVisual2> root);
    ~CompositionOverlay() override;

    CompositionOverlay(const CompositionOverlay&) = delete;
    CompositionOverlay& operator=(const CompositionOverlay&) = delete;

    void update(const NativeOverlayClient::Frame& frame) override;
    [[nodiscard]] GpuSurface getSurface() noexcept override;
    void release() noexcept override;

  private:
    ChildWindows& children;
    Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> composition;
    Microsoft::WRL::ComPtr<IDCompositionVisual2> tree;
    Microsoft::WRL::ComPtr<IDCompositionVisual2> holder;
    Microsoft::WRL::ComPtr<IDCompositionVisual2> content;
    std::int32_t width = 1;
    std::int32_t height = 1;
    std::int32_t windowWidth = 1;
    std::int32_t windowHeight = 1;
    bool shown = false;
};

} // namespace haylen::platform::windows
