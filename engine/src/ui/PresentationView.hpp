#pragma once

#include <array>
#include <memory>
#include <optional>

#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/PresentationStyle.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/paint/Panes.hpp"

namespace haylen::ui {

class Backend;
class Context;
class Gui;
class GuiLayer;
class Painter;

// Draws what a presentation shows around its screen and answers the gestures on it: the backdrop that dims what lies under a modal presentation, the surface with its shadow, the arrow of a popover and the grabber of a sheet, a drag that moves a sheet between its detents or a drawer and a card out, and a tap on the backdrop. What the person asked for that runs code of the app, such as a dismissal or another detent, waits for the next update, which takes it.
class PresentationView final {
  public:
    // What the person asked of the presentations while they drew, which the update performs.
    struct Requests {
        std::weak_ptr<Presentation> tapped;
        std::weak_ptr<Presentation> released;

        // The speed that the released surface moved at toward where it closes, in UI units per second.
        float speed = 0.0F;
        std::weak_ptr<Presentation> cycled;
    };

    PresentationView(Backend& drawing, Context& drawingContext, GuiLayer& pointerLayer);

    // Measures the screen of a presentation at the width of its area, finds where the anchor of a popover drew and keeps the frame for the gestures of the presentation.
    [[nodiscard]] PresentationStyle::Frame prepare(Presentation& presentation, Gui& gui);

    // Returns how the effect of the transition of the presentation poses its screen and surface, whose offset across spans the width of its surface toward the start edge and whose offset down spans the room under the top of its surface.
    [[nodiscard]] Transform getPose(const PresentationStyle::Layout& layout, const Navigation::Look& look) const;

    // Draws the backdrop, the surface, the arrow and the grabber before the screen draws over them, and follows the drags and taps of the topmost presentation, or of a presentation that is not modal.
    void drawChrome(Presentation& presentation, const PresentationStyle::Layout& layout, const Navigation::Look& look, const Transform& pose, bool interactive);
    void followRegions(Presentation& presentation, const PresentationStyle::Layout& layout, const Navigation::Look& look, math::Vec2 offset, const math::Rect2D& surface, std::optional<Panes::Id> pane);

    // Returns how much the GUIs behind the presentation shrink, from the layout it last drew with and how far it arrived.
    [[nodiscard]] float getBehindScale(const Presentation& presentation, const Navigation::Look& look) const;

    [[nodiscard]] Requests takeRequests() noexcept;

    // Whether a request of the person waits for the next update.
    [[nodiscard]] bool hasRequests() const noexcept {
        return !requests.tapped.expired() || !requests.released.expired() || !requests.cycled.expired();
    }

  private:
    void paintBackdrop(Painter& painter, float shown);
    void paintSurface(Painter& painter, const Presentation& presentation, const PresentationStyle::Layout& layout, math::Vec2 offset);
    void paintOuterShadow(Painter& painter, const math::Rect2D& surface, const std::array<float, 4>& radii);
    static void paintArrow(Painter& painter, const PresentationStyle::Layout& layout, math::Color color, float blur, bool translucent);
    void followDrag(Presentation& presentation, PresentationStyle::Drag drag, const math::Rect2D& surface);

    // Moves a sheet by the share that the content of its screen leaves it of the finger that drags that content, and returns whether the finger that drags the two is still down.
    [[nodiscard]] bool followContent(Presentation& presentation, const math::Rect2D& surface);
    void followBackdrop(Presentation& presentation, const math::Rect2D& surface, const Navigation::Look& look);

    // The distance a drag moves the surface toward where it closes, from the motion of the pointer since the press.
    [[nodiscard]] float getDragDistance(PresentationStyle::Drag drag, math::Vec2 dragged) const;

    Backend& backend;
    Context& context;
    GuiLayer& layer;
    Requests requests;
};

} // namespace haylen::ui
