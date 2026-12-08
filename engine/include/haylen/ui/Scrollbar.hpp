#pragma once

#include <optional>

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

class Context;
class Painter;

// A themed scroll bar in a lane of its own along the end edge of an area that scrolls and asks for one, the right edge or the left one of a right-to-left UI for a vertical area and the bottom edge for a horizontal one. The lane holds the gap that keeps the bar away from the content, the bar and the inset that keeps it away from the edges and the rounded corners of the area, so the bar never covers or touches the content. Its thumb shows which part of the content is in view, a drag of the thumb moves the content and a press on the track moves it by one view.
class Scrollbar final {
  public:
    // The fewest points of the screen between the content and the bar, whatever scale shrinks the UI.
    static constexpr float kMinimumGap = 4.0F;

    // The shortest a thumb gets, however long the content is.
    static constexpr float kMinThumb = 32.0F;

    // Returns the gap between the content and the bar in UI units: the theme metric, or the units that span the fewest points when the metric spans fewer on this screen.
    [[nodiscard]] static float getGap(float metric, float pointsPerUnit) noexcept;
    [[nodiscard]] static float getGap(const Context& context);

    // Returns the room a bar along the bottom edge, or along a side edge, takes across its axis: the gap, the bar and the inset, each rounded up to whole pixels of the screen, so the content and the bar keep their edges on the pixel grid of the layout and the gap never shrinks.
    [[nodiscard]] static float getLane(const Context& context, bool horizontal);

    // Returns the room content gives up while the bar shows when it ends `padding` away from the edge of the area, which is the part of the lane its padding leaves.
    [[nodiscard]] static float getReserve(const Context& context, float padding, bool horizontal);

    // Returns the part of a box inside the area of a bar that lies outside the lane of the bar, which is where content goes while the bar shows.
    [[nodiscard]] static math::Rect getContentBox(const Context& context, const math::Rect& area, const math::Rect& box, bool horizontal);

    // Places the bar in the lane of the area and takes the pointer there, and returns the offset the player asks for. A reversed bar starts at its far end, as a horizontal bar of a right-to-left UI does, and the ends of the track keep clear of corners of the area rounded by `radius`.
    [[nodiscard]] std::optional<double> interact(Context& context, const math::Rect& area, bool horizontal, bool reversed, double offset, double maximum, float viewLength, float radius = 0.0F);

    // What a bar paints: its track and its thumb in the coordinates its node paints in, whether the pointer hovers or holds it and how much it shows.
    struct Look {
        math::Rect track{};
        math::Rect thumb{};
        bool active = false;
        float alpha = 1.0F;

        friend bool operator==(const Look&, const Look&) = default;
    };

    // Returns the look of the bar as `interact` placed it, moved back by the offset from the coordinates its node paints in to the UI coordinates it drew in and faded by `alpha`, so a node records its bar again only once the look changes.
    [[nodiscard]] Look getLook(math::Vec2 drawOffset, float alpha) const noexcept;

    // Paints the track and the thumb of a look, which shows nothing while its alpha is 0 or its thumb is empty.
    static void paintLook(Painter& painter, Context& context, const Look& look);

    // Paints a thumb in its groove with the theme, lit while the pointer hovers or holds it, such as the bars that ImGui moves in the windows of `haylen.imgui`.
    static void paintThumb(Painter& painter, Context& context, const math::Rect& groove, const math::Rect& handle, bool active);

  private:
    // Returns the bar and its inset across the axis of the bar, rounded up to whole pixels, which places the bar on the pixel grid.
    [[nodiscard]] static float getBarReach(const Context& context, bool horizontal);

    // Returns the pixels in each UI unit across a bar along the bottom edge, or along a side edge.
    [[nodiscard]] static float getPixels(const Context& context, bool horizontal);

    math::Rect track;
    math::Rect thumb;
    bool hovered = false;
    bool held = false;
    bool grabbing = false;
    float grab = 0.0F;
};

} // namespace haylen::ui
