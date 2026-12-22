#include "runtime/windows/CompositionOverlay.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/windows/ChildWindows.hpp"

namespace haylen::platform::windows {

CompositionOverlay::CompositionOverlay(ChildWindows& owner, Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> device, Microsoft::WRL::ComPtr<IDCompositionVisual2> root) : children(owner), composition(std::move(device)), tree(std::move(root)) {
    HRESULT made = composition->CreateVisual(holder.GetAddressOf());
    made = SUCCEEDED(made) ? composition->CreateVisual(content.GetAddressOf()) : made;
    made = SUCCEEDED(made) ? holder->AddVisual(content.Get(), FALSE, nullptr) : made;
    if (FAILED(made)) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("DirectComposition made no visual for the overlay of a native view (0x{:08X}).", static_cast<unsigned long>(made)));
    }
}

CompositionOverlay::~CompositionOverlay() {
    if (!shown) {
        return;
    }

    const HRESULT removed = tree->RemoveVisual(holder.Get());
    if (FAILED(removed)) {
        core::Log::error("DirectComposition could not take away the overlay of a native view (0x{:08X}).", static_cast<unsigned long>(removed));
    }

    children.markComposed();
}

// The frame comes in framebuffer pixels, and the visual lies in the pixels of the client area of the window, which a window that caps its pixel density holds more of. A hidden overlay leaves the tree, so it composes nothing.
void CompositionOverlay::update(const NativeOverlayClient::Frame& frame) {
    const float scale = NativeWindow::getScale();
    width = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.width)));
    height = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.height)));
    windowWidth = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.width / scale)));
    windowHeight = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.height / scale)));
    holder->SetOffsetX(std::round(frame.rect.x / scale));
    holder->SetOffsetY(std::round(frame.rect.y / scale));

    if (frame.visible != shown) {
        shown = frame.visible;
        const HRESULT changed = shown ? tree->AddVisual(holder.Get(), FALSE, nullptr) : tree->RemoveVisual(holder.Get());
        if (FAILED(changed)) {
            core::Log::error("DirectComposition could not show or hide the overlay of a native view (0x{:08X}).", static_cast<unsigned long>(changed));
        }
    }

    children.markComposed();
}

GpuSurface CompositionOverlay::getSurface() noexcept {
    IDCompositionVisual* visual = content.Get();
    IDCompositionDevice2* device = composition.Get();
    return {.kind = GpuSurfaceKind::DirectComposition, .layer = reinterpret_cast<std::uint64_t>(visual), .window = reinterpret_cast<std::uint64_t>(NativeWindow::getHandle()), .display = reinterpret_cast<std::uint64_t>(device), .width = width, .height = height, .windowWidth = windowWidth, .windowHeight = windowHeight, .sampleCount = 1, .vsync = true, .transparent = true};
}

void CompositionOverlay::release() noexcept {
    delete this;
}

} // namespace haylen::platform::windows
