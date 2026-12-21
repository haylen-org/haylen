#include "ui/layers/DebugLayer.hpp"

#include <algorithm>
#include <utility>

#include <imgui_internal.h>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "ui/layers/ImGuiLayer.hpp"

namespace haylen::ui {

DebugLayer::DebugLayer(GuiLayer& guis, ImGuiLayer& imgui) noexcept : guiLayer(guis), imguiLayer(imgui), backend(imgui.getBackend()) {}

void DebugLayer::add(std::shared_ptr<Gui> gui) {
    if (std::ranges::find(added, gui) == added.end()) {
        added.push_back(std::move(gui));
    }
}

bool DebugLayer::beginWindows() {
    std::swap(added, drawn);
    added.clear();
    if (drawn.empty()) {
        windows.clear();
        return false;
    }

    backend.beginDeferring(this);
    firstWindow = backend.getImGuiContext()->WindowsActiveCount;
    return true;
}

// The windows that began since `beginWindows` are those of the debug tools, with their popups, which come to the front of every window of ImGui, so the pointer finds them over the GUIs of the app and the surface of the pick.
void DebugLayer::endWindows() {
    backend.endDeferring();
    collectWindows(firstWindow, windows);
    for (const Window& window : windows) {
        ImGui::BringWindowToDisplayFront(ImGui::FindWindowByID(window.id));
    }

    windowsFrame = backend.getImGuiContext()->FrameCount;
}

void DebugLayer::beginSurface() {
    backend.beginDeferring(this);
    firstSurface = backend.getImGuiContext()->WindowsActiveCount;
}

void DebugLayer::endSurface() {
    backend.endDeferring();
    collectWindows(firstSurface, surface);
    surfaceFrame = backend.getImGuiContext()->FrameCount;
}

void DebugLayer::collectWindows(int first, std::vector<Window>& found) const {
    found.clear();
    for (const ImGuiWindow* window : backend.getImGuiContext()->Windows) {
        const bool began = window->Active && !window->Hidden && window->BeginOrderWithinContext >= first;
        if (began && window->RootWindow == window && (window->Flags & ImGuiWindowFlags_NoMouseInputs) == 0) {
            found.push_back({.id = window->ID, .area = math::Rect::fromMinMax({window->Pos.x, window->Pos.y}, {window->Pos.x + window->Size.x, window->Pos.y + window->Size.y})});
        }
    }
}

// The input of a frame lands on what the frame before it showed, so windows that the last frame of ImGui left out take nothing.
bool DebugLayer::hasWindows() const {
    return windowsFrame == backend.getImGuiContext()->FrameCount && !windows.empty();
}

bool DebugLayer::hitTest(math::Vec2 point) const {
    const auto covers = [point](const Window& window) { return window.area.contains(point); };
    return (hasWindows() && std::ranges::any_of(windows, covers)) || isOnSurface(point);
}

bool DebugLayer::isOnSurface(math::Vec2 point) const {
    return surfaceFrame == backend.getImGuiContext()->FrameCount && std::ranges::any_of(surface, [point](const Window& window) { return window.area.contains(point); });
}

bool DebugLayer::isFocused() const {
    const GuiLayer::Focused focused = guiLayer.findFocused();
    return hasWindows() && focused.gui && std::ranges::find(drawn, focused.gui) != drawn.end();
}

// A press or a scroll that lands on a window of the debug tools belongs to this layer until it ends, and the layer of the GUIs, which finds the windows of the debug tools on top, hears it at once, while a press on the surface of the pick and on no window reaches ImGui. A pointer that hovers goes on down, so the layers between them still see where it hovers and the layer of the GUIs finds the windows under it, and it moves the pointer of ImGui over the surface.
bool DebugLayer::handlePointer(const PointerEvent& event) {
    using Kind = PointerEvent::Kind;
    const auto matches = [&event](const Pointer& pointer) { return pointer.device == event.device && pointer.id == event.id; };
    const auto pressed = std::ranges::find_if(pointers, matches);
    const auto onWindow = [this, &event] { return hasWindows() && std::ranges::any_of(windows, [&event](const Window& window) { return window.area.contains(event.position); }); };

    if (event.kind == Kind::Down) {
        std::erase_if(pointers, matches);
        const bool window = onWindow();
        const bool onSurface = !window && isOnSurface(event.position);
        pointers.push_back({.device = event.device, .id = event.id, .taken = window || onSurface, .surface = onSurface});
        if (window) {
            (void)guiLayer.handlePointer(event);
        } else if (onSurface) {
            imguiLayer.feed(event);
        }

        return window || onSurface;
    }

    if (pressed != pointers.end()) {
        const Pointer pointer = *pressed;
        if (event.kind == Kind::Up || event.kind == Kind::Cancel) {
            pointers.erase(pressed);
        }

        if (pointer.surface) {
            imguiLayer.feed(event);
        } else if (pointer.taken) {
            (void)guiLayer.handlePointer(event);
        }

        return pointer.taken;
    }

    if (event.kind == Kind::Wheel && onWindow()) {
        (void)guiLayer.handlePointer(event);
        return true;
    }

    if (event.kind == Kind::Move && !onWindow() && isOnSurface(event.position)) {
        imguiLayer.feed(event);
    }

    return false;
}

// The keys and the text belong to this layer while a node of a window of the debug tools has the focus, such as a field of the inspector.
bool DebugLayer::handleKey(const KeyEvent& event) {
    const auto held = std::ranges::find(keys, event.key);
    if (event.down && !event.repeat) {
        if (held != keys.end()) {
            keys.erase(held);
        }

        if (!isFocused()) {
            return false;
        }

        keys.push_back(event.key);
        (void)guiLayer.handleKey(event);
        return true;
    }

    if (held == keys.end()) {
        return false;
    }

    if (!event.down || event.cancelled) {
        keys.erase(held);
    }

    (void)guiLayer.handleKey(event);
    return true;
}

bool DebugLayer::handleText(const TextEvent& event) {
    if (!isFocused()) {
        return false;
    }

    (void)guiLayer.handleText(event);
    return true;
}

bool DebugLayer::handleAction(const ActionEvent& event) {
    const auto held = std::ranges::find(actions, event.action);
    if (event.down && !event.cancelled) {
        if (held != actions.end()) {
            actions.erase(held);
        }

        if (!isFocused()) {
            return false;
        }

        actions.push_back(event.action);
        (void)guiLayer.handleAction(event);
        return true;
    }

    if (held == actions.end()) {
        return false;
    }

    actions.erase(held);
    (void)guiLayer.handleAction(event);
    return true;
}

void DebugLayer::draw(const DrawContext& context) {
    backend.renderDeferred(context.renderer, this);
}

} // namespace haylen::ui
