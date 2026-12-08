#include "ui/layers/DebugLayer.hpp"

#include <algorithm>

#include <imgui_internal.h>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "ui/layers/ImGuiLayer.hpp"

namespace haylen::ui {

void DebugLayer::beginWindows() {
    Backend& backend = imguiLayer.getBackend();
    backend.beginDeferring(this);
    firstWindow = backend.getImGuiContext()->WindowsActiveCount;
}

// The windows that began since `beginWindows` are those of the debug tools, with their popups.
void DebugLayer::endWindows() {
    Backend& backend = imguiLayer.getBackend();
    backend.endDeferring();
    const ImGuiContext& state = *backend.getImGuiContext();
    windows.clear();
    for (const ImGuiWindow* window : state.Windows) {
        const bool drawn = window->Active && !window->Hidden && window->BeginOrderWithinContext >= firstWindow;
        if (drawn && window->RootWindow == window && (window->Flags & ImGuiWindowFlags_NoMouseInputs) == 0) {
            windows.push_back({.id = window->ID, .area = math::Rect::fromMinMax({window->Pos.x, window->Pos.y}, {window->Pos.x + window->Size.x, window->Pos.y + window->Size.y})});
        }
    }

    windowsFrame = state.FrameCount;
}

// The input of a frame lands on what the frame before it showed, so windows that the last frame of ImGui left out take nothing.
bool DebugLayer::hasWindows() const {
    return windowsFrame == imguiLayer.getBackend().getImGuiContext()->FrameCount && !windows.empty();
}

bool DebugLayer::hitTest(math::Vec2 point) const {
    return hasWindows() && std::ranges::any_of(windows, [point](const Window& window) { return window.area.contains(point); });
}

bool DebugLayer::isFocused() const {
    const ImGuiWindow* focused = imguiLayer.getBackend().getImGuiContext()->NavWindow;
    return hasWindows() && focused != nullptr && std::ranges::find(windows, focused->RootWindow->ID, &Window::id) != windows.end();
}

// A press or a scroll that lands on a window of the debug tools belongs to this layer until it ends, and a press of any other layer or of the game never reaches ImGui through it. A pointer that hovers over a window moves the pointer of ImGui and goes on down, since the ImGui layer hears the same move without effect and the layers between them still see where it hovers.
bool DebugLayer::handlePointer(const PointerEvent& event) {
    using Kind = PointerEvent::Kind;
    const auto matches = [&event](const Pointer& pointer) { return pointer.device == event.device && pointer.id == event.id; };
    const auto pressed = std::ranges::find_if(pointers, matches);

    if (event.kind == Kind::Down) {
        std::erase_if(pointers, matches);
        const bool taken = hitTest(event.position);
        pointers.push_back({.device = event.device, .id = event.id, .taken = taken});
        if (taken) {
            imguiLayer.feed(event);
        }

        return taken;
    }

    if (pressed != pointers.end()) {
        const bool taken = pressed->taken;
        if (event.kind == Kind::Up || event.kind == Kind::Cancel) {
            pointers.erase(pressed);
        }

        if (taken) {
            imguiLayer.feed(event);
        }

        return taken;
    }

    if (event.kind == Kind::Enter || event.kind == Kind::Leave || !hitTest(event.position)) {
        return false;
    }

    imguiLayer.feed(event);
    return event.kind != Kind::Move;
}

// The keys and the text belong to this layer while a window of the debug tools has the focus of ImGui, such as the filter of the inspector.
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
        imguiLayer.feed(event);
        return true;
    }

    if (held == keys.end()) {
        return false;
    }

    if (!event.down) {
        keys.erase(held);
    }

    imguiLayer.feed(event);
    return true;
}

bool DebugLayer::handleText(const TextEvent& event) {
    if (!isFocused()) {
        return false;
    }

    imguiLayer.feed(event);
    return true;
}

void DebugLayer::draw(const DrawContext& context) {
    imguiLayer.getBackend().renderDeferred(context.renderer, this);
}

} // namespace haylen::ui
