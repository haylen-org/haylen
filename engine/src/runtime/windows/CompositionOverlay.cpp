#include "runtime/windows/CompositionOverlay.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "runtime/windows/ChildWindows.hpp"

namespace haylen::platform::windows {

CompositionOverlay::CompositionOverlay(ChildWindows& owner, Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> device, std::uint32_t shownOn, HWND parent) : children(owner), composition(std::move(device)), output(shownOn), outputWindow(parent) {
    window.reset(ChildWindows::makeOverlayWindow(parent));
    HRESULT made = composition->CreateTargetForHwnd(window.get(), TRUE, target.GetAddressOf());
    made = SUCCEEDED(made) ? composition->CreateVisual(holder.GetAddressOf()) : made;
    made = SUCCEEDED(made) ? composition->CreateVisual(content.GetAddressOf()) : made;
    made = SUCCEEDED(made) ? holder->AddVisual(content.Get(), FALSE, nullptr) : made;
    made = SUCCEEDED(made) ? target->SetRoot(holder.Get()) : made;
    if (FAILED(made)) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("DirectComposition made no visual for the overlay of a native view (0x{:08X}).", static_cast<unsigned long>(made)));
    }
}

// The window goes with its target and its visuals, so the composition has nothing of it left to commit.
CompositionOverlay::~CompositionOverlay() {
    children.forget(reinterpret_cast<std::uint64_t>(window.get()));
}

// The frame comes in framebuffer pixels, and the window lies in the pixels of the client area of the window of its output, which a window of the app that caps its pixel density holds more of. The window of the overlay takes the place of the child of its layer, so the visual lies at the place of the overlay inside that child.
void CompositionOverlay::update(const NativeOverlayClient::Frame& frame) {
    const float scale = ChildWindows::getScale(output);
    width = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.width)));
    height = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.height)));
    windowWidth = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.width / scale)));
    windowHeight = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.height / scale)));
    const std::optional<std::array<int, 2>> origin = children.placeOverlay(window.get(), output, frame.layer, frame.visible);
    if (!origin) {
        return;
    }

    holder->SetOffsetX(std::round(frame.rect.x / scale) - static_cast<float>((*origin)[0]));
    holder->SetOffsetY(std::round(frame.rect.y / scale) - static_cast<float>((*origin)[1]));
    children.markComposed();
}

GpuSurface CompositionOverlay::getSurface() noexcept {
    IDCompositionVisual* visual = content.Get();
    IDCompositionDevice2* device = composition.Get();
    return {.kind = gpu::SurfaceKind::DirectComposition, .layer = reinterpret_cast<std::uint64_t>(visual), .window = reinterpret_cast<std::uint64_t>(outputWindow), .display = reinterpret_cast<std::uint64_t>(device), .width = width, .height = height, .windowWidth = windowWidth, .windowHeight = windowHeight, .sampleCount = 1, .vsync = true, .transparent = true};
}

void CompositionOverlay::release() noexcept {
    delete this;
}

} // namespace haylen::platform::windows
