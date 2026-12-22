#include "runtime/windows/ChildWindows.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <format>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/windows/CompositionOverlay.hpp"

namespace haylen::platform::windows {

std::uint64_t ChildWindows::getParent() {
    return reinterpret_cast<std::uint64_t>(NativeWindow::getHandle());
}

// The frame comes in framebuffer pixels, which a window that caps its pixel density holds fewer of than the pixels of its client area. A child takes no rotation or shear, so it lies over the rectangle that the scale and the translation of the transform give its node.
void ChildWindows::place(std::uint64_t window, const NativeViewClient::Frame& frame, NativeViewsClient::Interaction interaction) {
    const float scale = NativeWindow::getScale();
    const float left = (frame.rect.x * frame.linear.x + frame.translation.x) / scale;
    const float top = (frame.rect.y * frame.linear.w + frame.translation.y) / scale;
    const float width = frame.rect.width * std::abs(frame.linear.x) / scale;
    const float height = frame.rect.height * std::abs(frame.linear.w) / scale;

    Child& child = children[window];
    Placed& next = child.next;
    next.bounds = {static_cast<int>(std::lround(left)), static_cast<int>(std::lround(top)), static_cast<int>(std::lround(width)), static_cast<int>(std::lround(height))};
    next.clip = {static_cast<int>(std::lround(frame.clip.x / scale)) - next.bounds[0], static_cast<int>(std::lround(frame.clip.y / scale)) - next.bounds[1], static_cast<int>(std::lround(frame.clip.width / scale)), static_cast<int>(std::lround(frame.clip.height / scale))};
    next.radii = {static_cast<int>(std::lround(frame.radii.x / scale)), static_cast<int>(std::lround(frame.radii.y / scale)), static_cast<int>(std::lround(frame.radii.z / scale)), static_cast<int>(std::lround(frame.radii.w / scale))};
    next.holes.resize(frame.touchRegions.size());
    for (std::size_t index = 0; index < frame.touchRegions.size(); ++index) {
        const HaylenRect& region = frame.touchRegions[index];
        next.holes[index] = {static_cast<int>(std::lround(region.x / scale)) - next.bounds[0], static_cast<int>(std::lround(region.y / scale)) - next.bounds[1], static_cast<int>(std::lround(region.width / scale)), static_cast<int>(std::lround(region.height / scale))};
    }

    next.alpha = static_cast<int>(std::lround(std::clamp(frame.opacity, 0.0F, 1.0F) * 255.0F));
    next.visible = frame.visible && next.alpha > 0;
    next.enabled = interaction != NativeViewsClient::Interaction::None;
    child.pending = !child.placed || next != child.applied;
}

void ChildWindows::forget(std::uint64_t window) {
    children.erase(window);
}

NativeOverlayClient ChildWindows::openOverlay() {
    if (composition == nullptr) {
        startComposition();
    }

    auto* overlay = new CompositionOverlay(*this, composition, root);
    return overlay->getClient();
}

void ChildWindows::markComposed() noexcept {
    composed = true;
}

// The target lies over the children of the window, so what the overlays hold covers the child windows.
void ChildWindows::startComposition() {
    compositionLibrary.reset(LoadLibraryExW(L"dcomp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (compositionLibrary == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The overlays of native views need DirectComposition, which this Windows does not have.");
    }

    const auto create = reinterpret_cast<CreateComposition>(reinterpret_cast<void*>(GetProcAddress(compositionLibrary.get(), "DCompositionCreateDevice2")));
    if (create == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The overlays of native views need DirectComposition, and \"dcomp.dll\" has no function \"DCompositionCreateDevice2\".");
    }

    const HWND window = static_cast<HWND>(NativeWindow::getHandle());
    HRESULT made = create(nullptr, IID_PPV_ARGS(composition.GetAddressOf()));
    made = SUCCEEDED(made) ? composition->CreateTargetForHwnd(window, TRUE, target.GetAddressOf()) : made;
    made = SUCCEEDED(made) ? composition->CreateVisual(root.GetAddressOf()) : made;
    made = SUCCEEDED(made) ? target->SetRoot(root.Get()) : made;
    if (FAILED(made)) {
        composition.Reset();
        target.Reset();
        root.Reset();
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("DirectComposition could not compose the overlays of the native views of the window (0x{:08X}).", static_cast<unsigned long>(made)));
    }
}

void ChildWindows::blur() {
    SetFocus(static_cast<HWND>(NativeWindow::getHandle()));
}

// The bounds of every child that moved apply in one batch, and then the regions, the opacities and the input of the children that changed, and the overlays that changed join the composition.
void ChildWindows::commit() {
    if (composed) {
        composed = false;
        const HRESULT committed = composition->Commit();
        if (FAILED(committed)) {
            core::Log::error("DirectComposition could not show the overlays of the native views of plugins (0x{:08X}).", static_cast<unsigned long>(committed));
        }
    }

    const auto moved = std::ranges::count_if(children, [](const auto& entry) { return entry.second.pending; });
    if (moved == 0) {
        return;
    }

    HDWP batch = BeginDeferWindowPos(static_cast<int>(moved));
    for (auto& [window, child] : children) {
        if (!child.pending || batch == nullptr) {
            continue;
        }

        const Placed& next = child.next;
        const UINT shown = next.visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW;
        batch = DeferWindowPos(batch, reinterpret_cast<HWND>(window), nullptr, next.bounds[0], next.bounds[1], next.bounds[2], next.bounds[3], SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | shown);
    }

    if (batch == nullptr || EndDeferWindowPos(batch) == FALSE) {
        core::Log::error("Windows could not move the child windows of the native views of plugins. The system says: error {}.", GetLastError());
    }

    for (auto& [window, child] : children) {
        if (!child.pending) {
            continue;
        }

        const HWND handle = reinterpret_cast<HWND>(window);
        applyRegion(window, child.next);
        applyAlpha(window, child);
        if (!child.placed || child.next.enabled != child.applied.enabled) {
            EnableWindow(handle, child.next.enabled ? TRUE : FALSE);
        }

        child.applied = child.next;
        child.placed = true;
        child.pending = false;
    }
}

// The region of a child is its clip, with each rounded corner cut to its ellipse and the regions of the GUI taken out, and the window owns the region once it takes it.
void ChildWindows::applyRegion(std::uint64_t window, const Placed& placed) {
    const int width = placed.bounds[2];
    const int height = placed.bounds[3];
    HRGN region = CreateRectRgn(0, 0, width, height);

    // The corners run from the top left clockwise.
    const std::array<std::array<int, 2>, 4> corners{{{0, 0}, {width, 0}, {width, height}, {0, height}}};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const int radius = std::min({placed.radii[index], width / 2, height / 2});
        if (radius <= 0) {
            continue;
        }

        const int cornerLeft = corners[index][0] == 0 ? 0 : width - radius;
        const int cornerTop = corners[index][1] == 0 ? 0 : height - radius;
        const int ellipseLeft = corners[index][0] == 0 ? 0 : width - 2 * radius;
        const int ellipseTop = corners[index][1] == 0 ? 0 : height - 2 * radius;
        HRGN square = CreateRectRgn(cornerLeft, cornerTop, cornerLeft + radius, cornerTop + radius);
        HRGN round = CreateEllipticRgn(ellipseLeft, ellipseTop, ellipseLeft + 2 * radius + 1, ellipseTop + 2 * radius + 1);
        CombineRgn(square, square, round, RGN_DIFF);
        CombineRgn(region, region, square, RGN_DIFF);
        DeleteObject(square);
        DeleteObject(round);
    }

    HRGN clip = CreateRectRgn(placed.clip[0], placed.clip[1], placed.clip[0] + placed.clip[2], placed.clip[1] + placed.clip[3]);
    CombineRgn(region, region, clip, RGN_AND);
    DeleteObject(clip);
    for (const std::array<int, 4>& hole : placed.holes) {
        HRGN taken = CreateRectRgn(hole[0], hole[1], hole[0] + hole[2], hole[1] + hole[3]);
        CombineRgn(region, region, taken, RGN_DIFF);
        DeleteObject(taken);
    }

    if (SetWindowRgn(reinterpret_cast<HWND>(window), region, TRUE) == 0) {
        DeleteObject(region);
    }
}

// Windows fades a child window only as a layered window, which it allows for the children of apps whose manifest declares Windows 8 or later, as the manifest of the template of apps does.
void ChildWindows::applyAlpha(std::uint64_t window, Child& child) {
    if (child.next.alpha == 255 && !child.layered) {
        return;
    }

    const HWND handle = reinterpret_cast<HWND>(window);
    if (!child.layered) {
        SetWindowLongPtrW(handle, GWL_EXSTYLE, GetWindowLongPtrW(handle, GWL_EXSTYLE) | WS_EX_LAYERED);
        child.layered = true;
    }

    if (SetLayeredWindowAttributes(handle, 0, static_cast<BYTE>(child.next.alpha), LWA_ALPHA) == FALSE && !warnedFade) {
        warnedFade = true;
        core::Log::warning("Windows does not fade the child window of a native view of a plugin, which it allows only in an app whose manifest declares Windows 8 or later. The system says: error {}.", GetLastError());
    }
}

} // namespace haylen::platform::windows
