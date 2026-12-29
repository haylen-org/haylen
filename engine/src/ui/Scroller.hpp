#pragma once

#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "haylen/ui/input/FlingLimits.hpp"

namespace haylen::ui {

// The offset of one scrolling axis and the motion a player expects from it, in the feel of its physics: a finger drags the content and, unless the physics clamps, pulls it past the ends with a resistance that grows the farther it goes, a release flings it along the curve of its physics, content beyond an end springs back, the steps of a wheel glide to their place, fingers on a trackpad drag the content as a finger on the screen does, and a scroll to a place follows its target with a critically damped spring, also while the target moves. Offsets are doubles, so content millions of units long keeps its precision.
class Scroller final {
  public:
    // Takes the physics that the gestures of a finger and those of a wheel or a trackpad start with from now on, which a caller resolves for its platform, so neither is `ScrollPhysics::Platform`. A gesture keeps the physics it started with until it ends, the fast deceleration of `Bounce` suits areas that stop on pages or snap points, and an area whose content never shows past its ends, such as the lines of a text area, flings along the curve of its physics and stops at its ends.
    void setPhysics(ScrollPhysics finger, ScrollPhysics wheel, bool fastDeceleration, bool pastEnds) noexcept;

    // Sets how many points of the screen a unit of the offset covers, since a fling goes as far and lasts as long as its speed in points gives, whatever the size of the units of the UI, and how the lists of the system take a fling.
    void setScreen(double points, const FlingLimits& flings) noexcept;

    // The physics of the gesture that moves the content now, or of the last one.
    [[nodiscard]] ScrollPhysics getPhysics() const noexcept {
        return physics;
    }

    // Sets how far the content scrolls and how long the view is, which bounds how far the content stretches past an end. The offset stays within the new range, at once while nothing moves and through the spring of a motion otherwise.
    void setRange(double maximumValue, double viewLength) noexcept;

    [[nodiscard]] double getOffset() const noexcept {
        return offset;
    }
    [[nodiscard]] double getMaximum() const noexcept {
        return maximum;
    }

    // How far the offset lies past an end, negative before the start.
    [[nodiscard]] double getOverscroll() const noexcept;

    [[nodiscard]] double getVelocity() const noexcept {
        return velocity;
    }
    [[nodiscard]] double getTarget() const noexcept {
        return target;
    }

    // Where the content lies once a smooth scroll under way ends.
    [[nodiscard]] double getDestination() const noexcept {
        return isAnimating() ? target : clamp(offset);
    }
    [[nodiscard]] bool isAnimating() const noexcept {
        return motion == Motion::Animating;
    }
    [[nodiscard]] bool isResting() const noexcept {
        return motion == Motion::Resting;
    }

    // Whether the content moves on by itself within its range, as a fling, the glide of a wheel or a scroll to a place do.
    [[nodiscard]] bool isGliding() const noexcept {
        return motion == Motion::Flinging || motion == Motion::Animating;
    }

    // Whether the content moves by itself, as a glide does or the spring back from past an end, so the area asks for the next frame.
    [[nodiscard]] bool isMoving() const noexcept {
        return isGliding() || motion == Motion::Returning;
    }

    // Jumps to an offset within the range and stops.
    void jumpTo(double value) noexcept;

    // Returns how far a view `view` long moves so a span that starts `position` past its start and is `length` long shows whole, as little as it can, or so the span starts at the start of the view when it is longer than the view.
    [[nodiscard]] static double getNearestShift(double position, double length, double view) noexcept;

    // Moves the offset and the target of an animation together without changing the motion, as anchoring does when the content before the view changes.
    void shift(double delta) noexcept;

    // The speed that a fling of an area inside a chain of areas has left as it reaches an end, in units of the offset per second, and the time that passed since then.
    struct Handoff {
        double velocity = 0.0;
        float late = 0.0F;
    };

    // How far the content lies from its start and from its end in the linear distance of a pull, which is negative past that end.
    struct Room {
        double start = 0.0;
        double end = 0.0;
    };
    [[nodiscard]] Room getRoom() const noexcept;

    // Moves the content with a finger by a distance, by less and less of it past an end, as the finger moves at `speed` in units of the offset per second, which the content follows more slowly past an end. A `chained` drag belongs to an area inside others that take what the finger travels past its ends, so its fling stops at them and hands the speed it has left to the area around it.
    void drag(double delta, double speed, bool chained) noexcept;

    // Starts a drag of a finger that already travelled `distance` since the content stopped under it, so the content catches up with the finger at once. The drag is `chained` as `drag` describes.
    void grab(double distance, double speed, bool chained) noexcept;

    // Follows the wheel of a frame, whose distance and speed `toward` turns into a change of the offset, `-1` for an offset that grows toward the bottom or the right end. Fingers that touch the trackpad stop a fling, and fingers that leave it release the content with their speed as a finger that leaves the screen does.
    void follow(const Context::WheelScroll& wheel, double toward) noexcept;

    // Lets the finger go at `speed` in units of the offset per second: the content flings with it, or springs back when it lies past an end. The next step moves the fling by `late` seconds more than its own, which are below zero for a finger that let go within that step.
    void release(double speed, float late) noexcept;

    // Whether the finger let the content go within its range since the last call, so an area that snaps picks the place where the content lands.
    [[nodiscard]] bool takeRelease() noexcept {
        return std::exchange(released, false);
    }

    // The offset at which the motion of a release ends by itself, which may lie past an end.
    [[nodiscard]] double getLanding() const noexcept;

    // The direction of a release fast enough to turn a page, below zero toward the start and above it toward the end, or 0.
    [[nodiscard]] int getFlick() const noexcept;

    // Ends the motion of a release at an offset within the range instead of where it would end by itself, in one motion that starts at its speed and stops there. A fling that lands near its own end keeps its curve, and any other one takes the spring.
    void land(double value) noexcept;

    // The handoff of a chained fling that reaches its end within the next `seconds`, which the area hands on before the content moves, so the area around it moves on from the same frame.
    [[nodiscard]] std::optional<Handoff> findHandoff(float seconds) const noexcept;

    // Starts or retargets a smooth scroll to an offset within the range.
    void animateTo(double value) noexcept;

    // Scrolls smoothly by half of the view, back below zero and on above it, from the place where the step before it ends.
    void step(int direction) noexcept;

    // Jumps by the whole view, back below zero and on above it, for a screen reader, which reads the content at once and would find it still moving after a glide.
    void turnPage(int direction) noexcept;
    void stop() noexcept;

    // Advances the motion and returns whether the offset moved.
    bool update(float seconds) noexcept;

  private:
    enum class Motion : std::uint8_t {
        Resting,
        Dragging,
        Flinging,
        Returning,
        Animating,
    };

    // A fling of `Clamp` loses this share of its speed per second as the exponent of a decay. Every fling stops below the stop speed, in points of the screen per second.
    static constexpr double kFriction = 2.4;
    static constexpr double kStopSpeed = 12.0;

    // A release turns a page from this speed on, in points of the screen per second, as the pages of Android do.
    static constexpr double kFlickSpeed = 400.0;

    // A fling keeps its curve up to this many times the way that its speed alone gives it, since a longer one would crawl to its place.
    static constexpr double kLongestLanding = 2.0;

    // A fling of `Bounce` keeps 0.998 of its speed each millisecond, or 0.99 with the fast deceleration, as the scroll views of Apple platforms do, which these exponents of a decay per second give.
    static constexpr double kBounceFriction = 2.002002;
    static constexpr double kFastBounceFriction = 10.050336;

    // A fling of `Stretch` follows the spline of the lists of Android: the friction of a scroll times the deceleration of gravity on a screen of 160 points per inch sets its reach, and the curve of its position over its time turns at the inflexion.
    static constexpr double kSplineCoefficient = 9.80665 * 39.37 * 160.0 * 0.84;
    static constexpr double kSplineDecelerationRate = 2.3582017;
    static constexpr double kSplineInflexion = 0.35;

    // The angular frequency of the springs that return from past an end and follow a target, and that of the spring with which stretched content relaxes.
    static constexpr double kSpring = 18.0;
    static constexpr double kStretchSpring = 24.657;
    static constexpr double kSettleDistance = 0.5;

    // The share of the view that a step scrolls, which keeps half of what the person read in view.
    static constexpr double kStepShare = 0.5;

    // Content that a pull brings this close to an end lies at it, since the room to an end and the pull that fills it round apart.
    static constexpr double kEndTolerance = 1e-6;

    // Content pulled past an end by a distance moves by the share of the view this constant gives, which nears the whole view only for a pull far longer than it.
    static constexpr double kElasticity = 0.55;

    // Stretched content gives way as the lists of Android do, by a share of the view that grows with the share of the view that the pull reaches: a small part in a line and another one along a curve that nears its end within the first third. A fling that hits an end pulls at its speed times the impact.
    static constexpr double kStretchLinear = 0.016;
    static constexpr double kStretchCurve = 0.016;
    static constexpr double kStretchRate = std::numbers::e / 0.33;
    static constexpr double kStretchImpact = 13.0;

    // Where a fling that started its step at `startOffset` with `startVelocity`, `startTime` into a fling of `Stretch`, lies after `seconds`, with its speed.
    struct FlingState {
        double offset = 0.0;
        double velocity = 0.0;
    };
    [[nodiscard]] FlingState getFlingState(double startOffset, double startVelocity, double startTime, double seconds) const noexcept;

    // Finds where within a step of `seconds` a chained fling crosses an end, and keeps the speed it has there for the area around it.
    void findCrossing(double startOffset, double startVelocity, double startTime, float seconds) noexcept;

    // How much the content moves for each unit of a pull, which is less past an end.
    [[nodiscard]] double getFollowRate() const noexcept;

    // Returns the share of its distance that a fling of `Stretch` covered and the share of its distance per share of its time, at a share of its time from 0 to 1.
    struct SplinePoint {
        double position = 0.0;
        double slope = 0.0;
    };
    [[nodiscard]] static SplinePoint getSplinePoint(double time) noexcept;

    // Starts the fling of the speed of the content along the curve of the physics.
    void fling() noexcept;
    void advanceFling(float seconds) noexcept;

    // Whether the content never moves past its ends.
    [[nodiscard]] bool isClamping() const noexcept {
        return physics == ScrollPhysics::Clamp || !overscrolls;
    }

    [[nodiscard]] double clamp(double value) const noexcept;

    // Turns how far a pull reaches past an end into how far the content stretches, and back.
    [[nodiscard]] double stretch(double pull) const noexcept;
    [[nodiscard]] double unstretch(double overscroll) const noexcept;

    // Returns the share of the view that content stretches by for a pull of a share of the view, how fast it grows there, and the pull that gives a share.
    [[nodiscard]] static double getStretch(double pull) noexcept;
    [[nodiscard]] static double getStretchSlope(double pull) noexcept;
    [[nodiscard]] static double findPull(double share) noexcept;

    // Moves the offset by a distance of a pull, stretching past an end.
    void pull(double delta) noexcept;

    // Moves toward a goal the way a critically damped spring of an angular frequency does, exactly for any step, and rests once it arrives.
    void spring(double goal, double rate, float seconds) noexcept;

    // Goes on to the target with a spring that starts at the speed of the content and never passes its place.
    void approach() noexcept;

    // Lets stretched content go back to its end, and rests once it arrives.
    void relax(float seconds) noexcept;

    double offset = 0.0;
    double maximum = 0.0;
    double view = 0.0;
    double velocity = 0.0;

    // The speed of the pull that stretched content relaxes from.
    double pullVelocity = 0.0;
    double target = 0.0;
    double pointsPerUnit = 1.0;
    FlingLimits limits;

    // The time that the next step of a fling takes besides its own, below zero for the part of the step before the release.
    float lag = 0.0F;

    // The exponent of the decay of a fling that follows no spline, and the angular frequency of the spring that follows the target.
    double flingFriction = kFriction;
    double targetRate = kSpring;
    Motion motion = Motion::Resting;
    ScrollPhysics physics = ScrollPhysics::Clamp;
    ScrollPhysics fingerPhysics = ScrollPhysics::Clamp;
    ScrollPhysics wheelPhysics = ScrollPhysics::Clamp;
    bool fast = false;
    bool overscrolls = true;
    bool chained = false;
    bool released = false;

    // Whether the fling under way ends at the target.
    bool landing = false;
    std::optional<Handoff> handoff;

    // A fling of `Stretch` runs from its start over its distance and its time.
    double flingStart = 0.0;
    double flingDistance = 0.0;
    double flingDuration = 0.0;
    double flingTime = 0.0;
};

} // namespace haylen::ui
