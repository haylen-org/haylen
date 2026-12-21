#include "ui/layers/DebugLayer.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include <imgui_internal.h>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"

namespace haylen::ui {

DebugLayer::DebugLayer(GuiLayer& guis, Backend& drawing) noexcept : guiLayer(guis), backend(drawing) {}

void DebugLayer::add(std::shared_ptr<Gui> gui) {
    if (std::ranges::find(added, gui) == added.end()) {
        added.push_back(std::move(gui));
    }
}

void DebugLayer::addSurface(std::shared_ptr<Gui> gui) {
    if (std::ranges::find(addedSurfaces, gui) == addedSurfaces.end()) {
        addedSurfaces.push_back(std::move(gui));
    }
}

bool DebugLayer::beginWindows() {
    std::swap(added, drawn);
    std::swap(addedSurfaces, drawnSurfaces);
    added.clear();
    addedSurfaces.clear();
    if (drawn.empty() && drawnSurfaces.empty()) {
        windows.clear();
        return false;
    }

    backend.beginDeferring(this);
    firstWindow = backend.getImGuiContext()->WindowsActiveCount;
    return true;
}

// The root windows that began since `beginWindows` are those of the debug tools: the window of the surfaces with their nodes and the windows with their popups. They come to the front of every window of ImGui in the order they show, the window of the surfaces first, so the pointer finds them over the GUIs of the app and the windows over the surfaces.
void DebugLayer::endWindows() {
    backend.endDeferring();
    windows.clear();
    for (const ImGuiWindow* window : backend.getImGuiContext()->Windows) {
        const bool began = window->Active && !window->Hidden && window->BeginOrderWithinContext >= firstWindow;
        if (began && window->RootWindow == window && (window->Flags & ImGuiWindowFlags_NoMouseInputs) == 0) {
            windows.push_back({.id = window->ID, .surfaces = std::string_view(window->Name) == kSurfacesWindow, .area = math::Rect::fromMinMax({window->Pos.x, window->Pos.y}, {window->Pos.x + window->Size.x, window->Pos.y + window->Size.y})});
        }
    }

    std::ranges::stable_partition(windows, &Window::surfaces);
    for (const Window& window : windows) {
        ImGui::BringWindowToDisplayFront(ImGui::FindWindowByID(window.id));
    }

    windowsFrame = backend.getImGuiContext()->FrameCount;
}

// The input of a frame lands on what the frame before it showed, so windows that the last frame of ImGui left out take nothing.
bool DebugLayer::hasWindows() const {
    return windowsFrame == backend.getImGuiContext()->FrameCount && !windows.empty();
}

bool DebugLayer::hitTest(math::Vec2 point) const {
    return isOnWindow(point);
}

bool DebugLayer::isOnWindow(math::Vec2 point) const {
    return hasWindows() && std::ranges::any_of(windows, [point](const Window& window) { return window.area.contains(point); });
}

bool DebugLayer::isFocused() const {
    const GuiLayer::Focused focused = guiLayer.findFocused();
    return hasWindows() && focused.gui && (std::ranges::find(drawn, focused.gui) != drawn.end() || std::ranges::find(drawnSurfaces, focused.gui) != drawnSurfaces.end());
}

// A press or a scroll that lands on a window or a surface of the debug tools belongs to this layer until it ends, and the layer of the GUIs, which finds them on top, hears it at once. A pointer that hovers goes on down, so the layers between them still see where it hovers and the layer of the GUIs finds the windows and the surfaces under it.
bool DebugLayer::handlePointer(const PointerEvent& event) {
    using Kind = PointerEvent::Kind;
    const auto matches = [&event](const Pointer& pointer) { return pointer.device == event.device && pointer.id == event.id; };
    const auto pressed = std::ranges::find_if(pointers, matches);
    if (event.kind == Kind::Down) {
        std::erase_if(pointers, matches);
        const bool taken = isOnWindow(event.position);
        pointers.push_back({.device = event.device, .id = event.id, .taken = taken});
        if (taken) {
            (void)guiLayer.handlePointer(event);
        }

        return taken;
    }

    if (pressed != pointers.end()) {
        const Pointer pointer = *pressed;
        if (event.kind == Kind::Up || event.kind == Kind::Cancel) {
            pointers.erase(pressed);
        }

        if (pointer.taken) {
            (void)guiLayer.handlePointer(event);
        }

        return pointer.taken;
    }

    if (event.kind == Kind::Wheel && isOnWindow(event.position)) {
        (void)guiLayer.handlePointer(event);
        return true;
    }

    return false;
}

// The keys and the text belong to this layer while a node of a GUI of the debug tools has the focus, such as a field of the inspector.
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
