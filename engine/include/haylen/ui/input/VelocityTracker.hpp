#pragma once

#include <array>
#include <cstddef>

#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// Estimates how fast a finger moves from its recent samples, each with the time that the platform gave it, so a fling takes the speed of the finger as it lifts whatever the frame rate and however the samples fell between frames. It fits a curve of the second degree by least squares to the samples of the last tenth of a second, as the native touch toolkits do, and gives its slope at the newest sample. A finger that braked so hard that the curve turns back while the finger never did moves at no speed, so a fling never runs against the finger. A finger that rested longer than a pause before its newest sample moves at no speed.
class VelocityTracker final {
  public:
    static constexpr std::size_t kMaxSamples = 20;

    // The samples older than this before the newest one take no part, and a gap this long between two samples starts the motion again.
    static constexpr double kHorizon = 0.1;
    static constexpr double kPause = 0.04;

    // The end of the motion that the settled speed leaves out, and the part of the motion before it that the speed is the mean of, in seconds.
    static constexpr double kSettledTail = 1.0 / 60.0;
    static constexpr double kSettledSpan = 1.0 / 30.0;

    void add(double seconds, math::Vec2 position) noexcept;
    void clear() noexcept;

    // How far from its newest place a drag finds the finger in a frame that shows at a refresh, in seconds of the samples, so equal frames of a steady finger take equal steps however the samples fall between them. It is zero for a `refresh` of 0, which the platforms whose samples already come in step with the display tell, while the samples lie too close or too far apart, and once a sample that was due did not come, since the finger then rests.
    [[nodiscard]] math::Vec2 findDragOffset(double refresh) const noexcept;

    // The speed in the units of the positions per second, or zero without two samples of one motion.
    [[nodiscard]] math::Vec2 getVelocity() const noexcept;

    // The speed at a moment after the newest sample, which is zero once the finger rested there for a pause, as a finger that stops before it lifts does.
    [[nodiscard]] math::Vec2 getVelocity(double seconds) const noexcept;

    // The speed at the same moment as the scroll views of Apple platforms measure it, the mean over a thirtieth of a second that ends a sixtieth before the newest sample, so the touches of a finger that brakes as it lifts take no part. UIKit counts touches, the two steps before the last one, and the times here are those of a screen that reports 60 touches a second, so one flick has one speed at every rate. A motion too short for it takes the slope of the curve.
    [[nodiscard]] math::Vec2 getSettledVelocity(double seconds) const noexcept;

  private:
    // How a drag reads the samples of a screen that reads the finger at times of its own, as Android does: so long before the refresh that a frame shows, between two samples no closer and no farther apart than these, and past the newest one by at most half the way in time between the last two and never more than the last bound, in seconds.
    static constexpr double kResampleLatency = 0.005;
    static constexpr double kResampleLeastGap = 0.002;
    static constexpr double kResampleMostGap = 0.02;
    static constexpr double kResampleMostAhead = 0.008;

    // The gaps between the last samples whose longest one tells when the next sample is due.
    static constexpr std::size_t kResampleGaps = 3;

    struct Sample {
        double seconds = 0.0;
        math::Vec2 position;
    };

    // The samples of the motion that ends with the newest one, which begins after the last pause and within the horizon.
    [[nodiscard]] std::size_t countMotion() const noexcept;

    // Whether the finger rested for a pause between its newest sample and the moment.
    [[nodiscard]] bool hasRested(double seconds) const noexcept;

    // The position of the finger at a moment of a motion of so many samples, on the line between the samples around it.
    [[nodiscard]] math::Vec2 getPosition(double seconds, std::size_t count) const noexcept;

    // The slope at the newest sample of one coordinate of the samples, which a line fits when the samples cannot hold a curve.
    [[nodiscard]] double fit(std::size_t count, bool horizontal) const noexcept;

    // The slope of one coordinate, or zero when it points against the way the finger last moved.
    [[nodiscard]] float getSpeed(std::size_t count, bool horizontal) const noexcept;
    [[nodiscard]] const Sample& getRecent(std::size_t age) const noexcept;

    std::array<Sample, kMaxSamples> samples{};
    std::size_t next = 0;
    std::size_t stored = 0;
};

} // namespace haylen::ui
