#pragma once

#include <string>

#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Component.hpp"

namespace haylen::ui {

class Context;
class Painter;

// What the views that play media share: the round button that plays and pauses, the time written as a clock, and the share of the media at a point along a track, which grows toward the left in a right-to-left view.
class MediaControls final {
  public:
    // The common properties that a view of media starts with: it reads from left to right in every interface unless the app gives it another direction, as the players of every system do, so its track runs the way the triangle of play points.
    [[nodiscard]] static Component::CommonProperties makeDefaults();

    // Draws the round button with the action that a press takes: the triangle of play while the media waits, and the two bars of pause while it plays.
    static void paintPlayButton(Painter& painter, const math::Rect2D& button, bool playing, math::Color fill, math::Color icon);

    // Writes seconds as minutes and seconds, such as `3:07`.
    static void appendClock(std::string& value, double seconds);

    // Writes the playhead and the length as screen readers read them, such as `0:12 / 3:20`.
    static void appendProgress(std::string& value, double position, double duration);

    [[nodiscard]] static double toShare(const Context& context, const math::Rect2D& track, float x) noexcept;
    [[nodiscard]] static float toPoint(const Context& context, const math::Rect2D& track, double share) noexcept;
};

} // namespace haylen::ui
