#pragma once

#include <string_view>

namespace haylen::platform {

// Checks a number that the system tells about how it takes a finger, since a maker may set one that no app works with, such as a friction of 0, with which a list never stops.
class SystemValue final {
  public:
    // What the number is as a warning names it, and the numbers that Haylen works with.
    struct Range {
        std::string_view name;
        float least = 0.0F;
        float most = 0.0F;
    };

    // A tenth and ten times the friction of Android, between which the fastest fling lasts from half a second to twenty seconds.
    static constexpr Range kScrollFriction{.name = "the friction of its lists", .least = 0.0015F, .most = 0.15F};

    // A finger that only taps trembles by about a point, and a control for a finger is 48 points large, which a drag has to be able to leave.
    static constexpr Range kTouchSlop{.name = "the points that a finger travels before it drags", .least = 1.0F, .most = 48.0F};

    // A slowest fling as fast as a quick swipe, or a fastest one as slow as that, would leave no fling at all.
    static constexpr Range kMinimumFlingSpeed{.name = "the points per second of the slowest fling", .least = 1.0F, .most = 1000.0F};
    static constexpr Range kMaximumFlingSpeed{.name = "the points per second of the fastest fling", .least = 1000.0F, .most = 100000.0F};

    // The tip of a finger covers about 20 points, and a target larger than 100 would reach over its neighbors.
    static constexpr Range kTouchTarget{.name = "the points of what a finger presses", .least = 20.0F, .most = 100.0F};

    // A press shorter than a tenth of a second is a tap to every person, and one that waits longer than ten seconds never comes.
    static constexpr Range kDoubleClickInterval{.name = "the seconds between two clicks", .least = 0.1F, .most = 10.0F};
    static constexpr Range kDoubleTapInterval{.name = "the seconds between two taps", .least = 0.1F, .most = 10.0F};
    static constexpr Range kLongPressDuration{.name = "the seconds of a long press", .least = 0.1F, .most = 10.0F};

    // Returns the number, or 0 with a warning when it lies outside the range or is no number, so the engine goes on with a number of its own.
    [[nodiscard]] static float check(const Range& range, float value);
};

} // namespace haylen::platform
