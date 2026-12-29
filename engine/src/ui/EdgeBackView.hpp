#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/math/Rect2D.hpp"

namespace haylen::ui {

class Backend;
class Context;
class GuiLayer;
class Navigation;
class NavigationStack;

// The edge of a navigation stack that a finger drags to go back: a band over the start of its area, which takes only a drag into the area and leaves the presses and the other drags to the screen under it. What the finger asks for runs the hooks of the screens, so it waits for the next update.
class EdgeBackView final {
  public:
    EdgeBackView(Backend& drawing, Context& drawingContext, GuiLayer& pointerLayer, const Navigation& owner);

    // Shows the edge over the top screen of a stack, which drew in the area, and follows the finger that drags it.
    void show(NavigationStack& stack, const math::Rect2D& area);

    // Moves the stack by what the finger did since the last update.
    void update();

    // Whether a request of the person waits for the next update.
    [[nodiscard]] bool hasRequest() const noexcept {
        return request.has_value();
    }

  private:
    // What the finger asked for: to start, to move to a share of the way, to let go at a speed in widths of the area per second, both at once for a flick, or to return, as the system took the finger away.
    struct Request {
        enum class Kind : std::uint8_t {
            Begin,
            Drag,
            Release,
            Flick,
            Return,
        };

        std::weak_ptr<NavigationStack> stack;
        Kind kind = Kind::Begin;
        float value = 0.0F;
    };

    // The width of the band in points of the screen, past what the safe area leaves at the edge.
    static constexpr float kWidth = 20.0F;

    void follow(NavigationStack& stack, float width, float side);

    Backend& backend;
    Context& context;
    GuiLayer& layer;
    const Navigation& navigation;
    std::optional<Request> request;
};

} // namespace haylen::ui
