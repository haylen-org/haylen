#include "runtime/windows/ChildWindows.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/windows/CompositionOverlay.hpp"

namespace haylen::platform::windows {

std::uint64_t ChildWindows::getParent(std::uint32_t output) const {
    if (output == 0) {
        return reinterpret_cast<std::uint64_t>(NativeWindow::getHandle());
    }

    const auto found = outputWindows.find(output);
    return found != outputWindows.end() ? reinterpret_cast<std::uint64_t>(found->second) : 0;
}

float ChildWindows::getScale(std::uint32_t output) {
    return output == 0 ? NativeWindow::getScale() : 1.0F;
}

void ChildWindows::followOutput(std::uint32_t output, HWND window) {
    outputWindows[output] = window;
}

// The views of the output already went with their nodes, so only the windows of overlays are left, which become windows of messages alone until their owners end them.
void ChildWindows::closeOutput(std::uint32_t output) {
    outputWindows.erase(output);
    for (auto entry = children.begin(); entry != children.end();) {
        if (entry->second.output != output) {
            ++entry;
            continue;
        }

        const HWND window = reinterpret_cast<HWND>(entry->first);
        ShowWindow(window, SW_HIDE);
        SetParent(window, HWND_MESSAGE);
        entry = children.erase(entry);
    }
}

// The frame comes in framebuffer pixels, which a window that caps its pixel density holds fewer of than the pixels of its client area. A child takes no rotation or shear, so it lies over the rectangle that the scale and the translation of the transform give its node.
void ChildWindows::place(std::uint64_t window, std::uint32_t output, const NativeViewClient::Frame& frame, NativeViewsClient::Interaction interaction) {
    const float scale = getScale(output);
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
    child.output = output;
    child.layer = frame.layer;
    child.frame = currentFrame;
    child.pending = !child.placed || next != child.applied;
}

void ChildWindows::forget(std::uint64_t window) {
    children.erase(window);
}

NativeOverlayClient ChildWindows::openOverlay(std::uint32_t output) {
    const HWND parent = reinterpret_cast<HWND>(getParent(output));
    if (parent == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The output of the GUI over a native view shows no window, so no overlay opens over the view.");
    }

    if (composition == nullptr) {
        startComposition();
    }

    auto* overlay = new CompositionOverlay(*this, composition, output, parent);
    return overlay->getClient();
}

// The window of an overlay holds no surface of its own, so only its visual shows, and it answers every test of the pointer as transparent, so the pointer reaches the child of the view under it, which belongs to the same thread, or the window of the app through the holes of the region. The class registers once for the process.
HWND ChildWindows::makeOverlayWindow(HWND parent) {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &overlayProcedure;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = kOverlayClass;
    if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("Windows refused the class of the overlays of native views. The system says: error {}.", GetLastError()));
    }

    const HWND window = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP, kOverlayClass, L"", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 0, 0, parent, nullptr, instance, nullptr);
    if (window == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("Windows refused the window of an overlay of a native view. The system says: error {}.", GetLastError()));
    }

    return window;
}

// The overlay takes the region of the child, so it covers exactly what shows of the view, and the window of the app shows the content of the GUIs through the holes where the GUI takes the pointer, as it does through the holes of the child.
std::optional<std::array<int, 2>> ChildWindows::placeOverlay(HWND window, std::uint32_t output, std::uint32_t layer, bool visible) {
    if (getParent(output) == 0) {
        return std::nullopt;
    }

    const auto view = std::ranges::find_if(children, [&](const auto& entry) { return !entry.second.overlay && entry.second.output == output && entry.second.layer == layer && entry.second.frame == currentFrame; });
    Child& overlay = children[reinterpret_cast<std::uint64_t>(window)];
    overlay.overlay = true;
    overlay.output = output;
    overlay.layer = layer;
    overlay.frame = currentFrame;
    if (view == children.end()) {
        overlay.next.visible = false;
        overlay.pending = !overlay.placed || overlay.next != overlay.applied;
        return std::nullopt;
    }

    const Child& child = view->second;
    overlay.next = child.next;
    overlay.next.alpha = 255;
    overlay.next.enabled = true;
    overlay.next.visible = visible && child.next.visible;
    overlay.pending = !overlay.placed || overlay.next != overlay.applied;
    return std::array<int, 2>{child.next.bounds[0], child.next.bounds[1]};
}

void ChildWindows::markComposed() noexcept {
    composed = true;
}

void ChildWindows::startComposition() {
    compositionLibrary.reset(LoadLibraryExW(L"dcomp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (compositionLibrary == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The overlays of native views need DirectComposition, which this Windows does not have.");
    }

    const auto create = reinterpret_cast<CreateComposition>(reinterpret_cast<void*>(GetProcAddress(compositionLibrary.get(), "DCompositionCreateDevice2")));
    if (create == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The overlays of native views need DirectComposition, and \"dcomp.dll\" has no function \"DCompositionCreateDevice2\".");
    }

    const HRESULT made = create(nullptr, IID_PPV_ARGS(composition.GetAddressOf()));
    if (FAILED(made)) {
        composition.Reset();
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("DirectComposition could not compose the overlays of the native views of the window (0x{:08X}).", static_cast<unsigned long>(made)));
    }
}

void ChildWindows::blur(std::uint32_t output) const {
    if (const std::uint64_t parent = getParent(output); parent != 0) {
        SetFocus(reinterpret_cast<HWND>(parent));
    }
}

// The overlays that changed join the composition, the bounds and the order of the windows that moved apply in one batch for each output, and then the regions, the opacities and the input of the windows that changed. A change of the order restacks every window, each one right under the window above it among the children of the window of its output.
void ChildWindows::commit() {
    if (composed) {
        composed = false;
        const HRESULT committed = composition->Commit();
        if (FAILED(committed)) {
            core::Log::error("DirectComposition could not show the overlays of the native views of plugins (0x{:08X}).", static_cast<unsigned long>(committed));
        }
    }

    ++currentFrame;
    const std::vector<HWND> stacking = getStacking();
    const bool restacked = stacking != stacked;
    if (!restacked && std::ranges::none_of(children, [](const auto& entry) { return entry.second.pending; })) {
        return;
    }

    for (auto first = stacking.begin(); first != stacking.end();) {
        const std::uint32_t output = getChild(*first).output;
        const auto last = std::find_if(first, stacking.end(), [this, output](HWND window) { return getChild(window).output != output; });
        moveWindows(std::span(first, last), restacked);
        first = last;
    }

    stacked = stacking;
    for (auto& [window, child] : children) {
        if (!child.pending) {
            continue;
        }

        const HWND handle = reinterpret_cast<HWND>(window);
        applyRegion(handle, child.next);
        if (!child.overlay) {
            applyAlpha(handle, child);
        }

        // A child that overlaps a sibling draws only what lies outside the siblings above it, so the order of the stack holds for what the plugin paints too.
        if (!child.placed && !child.overlay) {
            SetWindowLongPtrW(handle, GWL_STYLE, GetWindowLongPtrW(handle, GWL_STYLE) | WS_CLIPSIBLINGS);
        }

        if (!child.overlay && (!child.placed || child.next.enabled != child.applied.enabled)) {
            EnableWindow(handle, child.next.enabled ? TRUE : FALSE);
        }

        child.applied = child.next;
        child.placed = true;
        child.pending = false;
    }
}

// Windows takes the windows of one parent alone in a batch, so the children of each window of the app or of an output move in a batch of their own.
void ChildWindows::moveWindows(std::span<const HWND> siblings, bool restacked) const {
    const auto moved = std::ranges::count_if(siblings, [this, restacked](HWND window) { return restacked || getChild(window).pending; });
    if (moved == 0) {
        return;
    }

    HDWP batch = BeginDeferWindowPos(static_cast<int>(moved));
    HWND above = HWND_TOP;
    for (const HWND window : siblings) {
        const Child& child = getChild(window);
        if (batch != nullptr && (restacked || child.pending)) {
            const Placed& next = child.next;
            const UINT shown = next.visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW;
            const UINT order = restacked ? 0U : static_cast<UINT>(SWP_NOZORDER);
            batch = DeferWindowPos(batch, window, above, next.bounds[0], next.bounds[1], next.bounds[2], next.bounds[3], SWP_NOACTIVATE | SWP_NOOWNERZORDER | order | shown);
        }

        above = window;
    }

    if (batch == nullptr || EndDeferWindowPos(batch) == FALSE) {
        core::Log::error("Windows could not move the child windows of the native views of plugins. The system says: error {}.", GetLastError());
    }
}

const ChildWindows::Child& ChildWindows::getChild(HWND window) const {
    return children.at(reinterpret_cast<std::uint64_t>(window));
}

std::vector<HWND> ChildWindows::getStacking() const {
    std::vector<HWND> stacking;
    stacking.reserve(children.size());
    for (const auto& entry : children) {
        stacking.push_back(reinterpret_cast<HWND>(entry.first));
    }

    // clang-format off
    std::ranges::stable_sort(stacking, [this](HWND first, HWND second) {
        const Child& upper = getChild(first);
        const Child& lower = getChild(second);
        if (upper.output != lower.output) {
            return upper.output < lower.output;
        }

        if (upper.layer != lower.layer) {
            return upper.layer > lower.layer;
        }

        return upper.overlay && !lower.overlay;
    });
    // clang-format on
    return stacking;
}

// The region of a window is its clip, with each rounded corner cut to its ellipse and the regions of the GUI taken out, and the window owns the region once it takes it.
void ChildWindows::applyRegion(HWND window, const Placed& placed) {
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

    if (SetWindowRgn(window, region, TRUE) == 0) {
        DeleteObject(region);
    }
}

// Windows fades a child window only as a layered window, which it allows for the children of apps whose manifest declares Windows 8 or later, as the manifest of the engine that every app embeds does. A layered child keeps a redirection bitmap of its own, so every child of a window of the app without one, such as a transparent window that Direct3D draws, is layered from its first place, since a child that is not layered draws into the bitmap of its parent and shows nothing there.
void ChildWindows::applyAlpha(HWND window, Child& child) {
    if (child.next.alpha == 255 && !child.layered && hasRedirection(child.output)) {
        return;
    }

    if (!child.layered) {
        SetWindowLongPtrW(window, GWL_EXSTYLE, GetWindowLongPtrW(window, GWL_EXSTYLE) | WS_EX_LAYERED);
        child.layered = true;
    }

    if (SetLayeredWindowAttributes(window, 0, static_cast<BYTE>(child.next.alpha), LWA_ALPHA) == FALSE && !warnedFade) {
        warnedFade = true;
        core::Log::error("Windows could not fade the child window of a native view of a plugin. The system says: error {}.", GetLastError());
    }
}

bool ChildWindows::hasRedirection(std::uint32_t output) const {
    const auto parent = reinterpret_cast<HWND>(getParent(output));
    return (GetWindowLongPtrW(parent, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP) == 0;
}

LRESULT CALLBACK ChildWindows::overlayProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    // clang-format off
    return BoundaryGuard::run(__func__, 0, [&]() -> LRESULT {
        if (message == WM_NCHITTEST) {
            return HTTRANSPARENT;
        }

        if (message == WM_MOUSEACTIVATE) {
            return MA_NOACTIVATE;
        }

        return DefWindowProcW(window, message, wParam, lParam);
    });
    // clang-format on
}

} // namespace haylen::platform::windows
