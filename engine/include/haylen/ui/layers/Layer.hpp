#pragma once

#include <limits>

#include "haylen/math/Vec2.hpp"
#include "haylen/ui/input/ActionEvent.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/TextEvent.hpp"

namespace haylen::ui {

class AccessibilityTree;
class Context;
class DrawList;

// A layer of the UI that draws in the order of the layer stack and hears the input that the layers above it leave, such as the GUIs of the app, the debug tools or an immediate-mode GUI that a plugin brings. The input router hands every event to the layers from the top, and the first layer that takes an event ends its way down. A layer that takes a press keeps every later event of that pointer, key or action until it is released, and the layers above it that heard the press and let it pass hear a cancel.
class Layer {
  public:
    // The order of the GUIs of the app, which a layer of a lower order draws under and a layer of a higher order draws over, and the order of the debug tools, above every other layer.
    static constexpr int kGuiOrder = 0;
    static constexpr int kDebugOrder = std::numeric_limits<int>::max();

    // The list that a layer paints into in its turn, in UI units over the display, which the stack replays in a pane of the layer, so what a layer paints stacks with the GUIs and lies over native views the way the GUIs do.
    struct DrawContext {
        DrawList& list;
    };

    Layer() = default;
    virtual ~Layer() = default;

    Layer(const Layer&) = delete;
    Layer& operator=(const Layer&) = delete;

    // The place of the layer in the stack, which the stack reads once when the layer is added. Layers of the same order draw in the order they were added.
    [[nodiscard]] virtual int getOrder() const noexcept = 0;

    // Whether what the layer drew in the last frame covers a point in UI units, which is what the person saw.
    [[nodiscard]] virtual bool hitTest(math::Vec2 point) const;

    // Each handler returns whether the layer takes the event. A layer that lets a press pass vetoes its capture, so the press goes on to the layers below. The default pointer handler takes the pointer where the hit test covers it, and the others take nothing.
    virtual bool handlePointer(const PointerEvent& event);
    virtual bool handleKey(const KeyEvent& event);
    virtual bool handleText(const TextEvent& event);
    virtual bool handleAction(const ActionEvent& event);

    // Whether the layer uses the mouse or the keyboard in this frame, which gameplay input then leaves alone. The router passes whether the layer holds the press of the mouse or covers it by its hit test, or holds a key, which the default answers take. A layer that keeps the mouse or the keyboard by rules of its own answers by them.
    [[nodiscard]] virtual bool isUsingPointer(bool held) const;
    [[nodiscard]] virtual bool isUsingKeyboard(bool held) const;

    // Whether the layer uses the wheel of the mouse in this frame, which the controls of cameras then leave alone. The default answer is the one for the mouse, and a layer that hears the mouse and never scrolls answers false.
    [[nodiscard]] virtual bool isUsingWheel(bool held) const;

    // Whether a finger whose press the layer just took lands on the UI, which then keeps the finger until it lifts, while a finger that lands on the game, such as on a play area that hears presses only to take the focus, stays the app's. The router asks once, right after the layer took the press, and the default answer takes every press the layer took.
    [[nodiscard]] virtual bool isUsingPress(const PointerEvent& down) const;

    // Paints the layer in its turn, over the layers under it.
    virtual void draw(const DrawContext& context);

    // Whether what the layer shows still moves, so an app that redraws on change keeps drawing frames.
    [[nodiscard]] virtual bool isAnimating() const;

    // Adds the elements that screen readers read for what the layer shows, in UI units, while the platform or the app wants the tree.
    virtual void describeAccessibility(AccessibilityTree& tree, const Context& context);
};

} // namespace haylen::ui
