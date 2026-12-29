#include "ui/Scroller.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace haylen::ui {

double Scroller::clamp(double value) const noexcept {
    return std::clamp(value, 0.0, maximum);
}

void Scroller::setPhysics(ScrollPhysics finger, ScrollPhysics wheel, bool fastDeceleration, bool pastEnds) noexcept {
    fingerPhysics = finger;
    wheelPhysics = wheel;
    fast = fastDeceleration;
    overscrolls = pastEnds;
}

void Scroller::setScreen(double points, const FlingLimits& flings) noexcept {
    limits = flings;
    if (points > 0.0) {
        pointsPerUnit = points;
    }
}

// Content moves past an end the way a rubber band does: by the pull while the pull is short, and toward the length of the view as the pull grows. Content that stretches gives way by a small share of the view alone, however far the pull goes, and content that clamps never moves past an end.
double Scroller::stretch(double pull) const noexcept {
    if (view <= 0.0 || isClamping()) {
        return 0.0;
    }

    const double share = std::fabs(pull) / view;
    if (physics == ScrollPhysics::Stretch) {
        return std::copysign(view * getStretch(std::min(share, 1.0)), pull);
    }

    return std::copysign(view * (1.0 - 1.0 / (share * kElasticity + 1.0)), pull);
}

double Scroller::unstretch(double overscroll) const noexcept {
    if (view <= 0.0 || isClamping()) {
        return 0.0;
    }

    const double share = std::fabs(overscroll) / view;
    if (physics == ScrollPhysics::Stretch) {
        return std::copysign(view * findPull(share), overscroll);
    }

    const double reach = std::min(share, 0.999);
    return std::copysign(view * reach / (kElasticity * (1.0 - reach)), overscroll);
}

double Scroller::getStretch(double pull) noexcept {
    return kStretchLinear * pull + kStretchCurve * (1.0 - std::exp(-kStretchRate * pull));
}

// The curve only ever flattens, so the steps of Newton from its start come up to the pull and never pass it.
double Scroller::findPull(double share) noexcept {
    if (share >= getStretch(1.0)) {
        return 1.0;
    }

    double pull = 0.0;
    for (int step = 0; step < 16; ++step) {
        pull += (share - getStretch(pull)) / getStretchSlope(pull);
    }

    return pull;
}

double Scroller::getStretchSlope(double pull) noexcept {
    return kStretchLinear + kStretchCurve * kStretchRate * std::exp(-kStretchRate * pull);
}

// The spline runs through a curve whose time and position are both cubic in one parameter, so the time is solved for the parameter by halving, and the slope is the ratio of their derivatives.
Scroller::SplinePoint Scroller::getSplinePoint(double time) noexcept {
    constexpr double kStartTension = 0.5;
    constexpr double kTimeStart = kStartTension * kSplineInflexion;
    constexpr double kTimeEnd = kSplineInflexion;
    const double goal = std::clamp(time, 0.0, 1.0);

    double low = 0.0;
    double high = 1.0;
    double parameter = 0.5;
    for (int step = 0; step < 48; ++step) {
        parameter = (low + high) * 0.5;
        const double weight = 3.0 * parameter * (1.0 - parameter);
        const double reached = weight * ((1.0 - parameter) * kTimeStart + parameter * kTimeEnd) + parameter * parameter * parameter;
        if (reached > goal) {
            high = parameter;
        } else {
            low = parameter;
        }
    }

    const double weight = 3.0 * parameter * (1.0 - parameter);
    const double weightSlope = 3.0 - 6.0 * parameter;
    const double square = 3.0 * parameter * parameter;
    const double timeSlope = weightSlope * ((1.0 - parameter) * kTimeStart + parameter * kTimeEnd) + weight * (kTimeEnd - kTimeStart) + square;
    const double positionSlope = weightSlope * ((1.0 - parameter) * kStartTension + parameter) + weight * (1.0 - kStartTension) + square;
    const double position = weight * ((1.0 - parameter) * kStartTension + parameter) + parameter * parameter * parameter;
    return {.position = position, .slope = timeSlope > 0.0 ? positionSlope / timeSlope : 0.0};
}

void Scroller::pull(double delta) noexcept {
    const double inside = clamp(offset);
    const double reach = inside + unstretch(offset - inside) + delta;
    const double edge = clamp(reach);
    const double past = reach - edge;
    offset = std::fabs(past) < kEndTolerance ? edge : edge + stretch(past);
}

void Scroller::setRange(double maximumValue, double viewLength) noexcept {
    maximum = std::max(0.0, maximumValue);
    view = std::max(0.0, viewLength);
    target = clamp(target);

    if (motion == Motion::Resting) {
        offset = clamp(offset);
    } else if (motion == Motion::Flinging && offset != clamp(offset)) {
        motion = Motion::Returning;
    }
}

double Scroller::getOverscroll() const noexcept {
    return offset - clamp(offset);
}

double Scroller::getNearestShift(double position, double length, double view) noexcept {
    if (position < 0.0 || length > view) {
        return position;
    }

    return position + length > view ? position + length - view : 0.0;
}

void Scroller::jumpTo(double value) noexcept {
    offset = clamp(value);
    target = offset;
    velocity = 0.0;
    motion = Motion::Resting;
}

void Scroller::shift(double delta) noexcept {
    offset += delta;
    target = clamp(target + delta);
    flingStart += delta;

    if (motion == Motion::Resting) {
        offset = clamp(offset);
    }
}

Scroller::Room Scroller::getRoom() const noexcept {
    const double inside = clamp(offset);
    const double reach = inside + unstretch(offset - inside);
    return {.start = reach, .end = maximum - reach};
}

// Past an end the content moves by the slope of its stretch, which falls as the pull grows.
double Scroller::getFollowRate() const noexcept {
    const double overscroll = getOverscroll();
    if (overscroll == 0.0 || view <= 0.0) {
        return 1.0;
    }

    const double share = std::fabs(unstretch(overscroll)) / view;
    if (physics == ScrollPhysics::Stretch) {
        return getStretchSlope(share);
    }

    const double reach = share * kElasticity + 1.0;
    return kElasticity / (reach * reach);
}

// The speed follows the content, which moves less than the finger past an end, so a release there springs back without flinging further out.
void Scroller::drag(double delta, double speed, bool chainedValue) noexcept {
    chained = chainedValue;
    motion = Motion::Dragging;
    pull(delta);
    velocity = speed * getFollowRate();
}

void Scroller::grab(double distance, double speed, bool chainedValue) noexcept {
    physics = fingerPhysics;
    handoff.reset();
    drag(distance, speed, chainedValue);
}

void Scroller::follow(const Context::WheelScroll& wheel, double toward) noexcept {
    if (wheel.touched && motion == Motion::Flinging) {
        stop();
    }

    if (wheel.motion != Context::WheelScroll::Motion::None && motion != Motion::Dragging) {
        physics = wheelPhysics;
        chained = false;
    }

    const double delta = toward * static_cast<double>(wheel.distance);
    switch (wheel.motion) {
    case Context::WheelScroll::Motion::Glide:
        animateTo((motion == Motion::Animating ? target : clamp(offset)) + delta);
        break;
    case Context::WheelScroll::Motion::Drag:
        drag(delta, toward * static_cast<double>(wheel.velocity), false);
        break;
    case Context::WheelScroll::Motion::Free:
        jumpTo(offset + delta);
        break;
    case Context::WheelScroll::Motion::None:
        break;
    }

    if (wheel.lifted && motion == Motion::Dragging) {
        release(toward * static_cast<double>(wheel.velocity), wheel.late);
    }
}

void Scroller::release(double speed, float late) noexcept {
    velocity = speed * getFollowRate();
    released = getOverscroll() == 0.0;
    if (!released) {
        motion = Motion::Returning;
        pullVelocity = speed;
    } else if (std::fabs(velocity) * pointsPerUnit > static_cast<double>(limits.minimumSpeed)) {
        const double fastest = static_cast<double>(limits.maximumSpeed) / pointsPerUnit;
        velocity = std::clamp(velocity, -fastest, fastest);
        lag = late;
        fling();
    } else {
        stop();
    }
}

std::optional<Scroller::Handoff> Scroller::findHandoff(float seconds) const noexcept {
    if (motion != Motion::Flinging || !chained) {
        return std::nullopt;
    }

    Scroller probe = *this;
    probe.handoff.reset();
    probe.update(seconds);
    return probe.handoff;
}

// A fling of `Stretch` reaches as far and lasts as long as its speed gives on the spline, whose start matches that speed. The spline holds for points of the screen alone, since its reach grows faster than its speed.
void Scroller::fling() noexcept {
    motion = Motion::Flinging;
    landing = false;
    flingTime = 0.0;
    if (physics != ScrollPhysics::Stretch) {
        flingFriction = physics == ScrollPhysics::Clamp ? kFriction : (fast ? kFastBounceFriction : kBounceFriction);
        return;
    }

    const double friction = static_cast<double>(limits.friction) * kSplineCoefficient;
    const double reach = std::log(kSplineInflexion * std::fabs(velocity) * pointsPerUnit / friction);
    const double exponent = kSplineDecelerationRate - 1.0;
    flingStart = offset;
    flingDistance = std::copysign(friction * std::exp(kSplineDecelerationRate / exponent * reach) / pointsPerUnit, velocity);
    flingDuration = std::exp(reach / exponent);
}

double Scroller::getLanding() const noexcept {
    if (motion != Motion::Flinging) {
        return offset;
    }

    return physics == ScrollPhysics::Stretch ? flingStart + flingDistance : offset + velocity / flingFriction;
}

int Scroller::getFlick() const noexcept {
    if (std::fabs(velocity) * pointsPerUnit < kFlickSpeed) {
        return 0;
    }

    return velocity < 0.0 ? -1 : 1;
}

// A curve that takes its share of the time as well as of the way starts at the same speed.
void Scroller::land(double value) noexcept {
    target = clamp(value);
    const double start = physics == ScrollPhysics::Stretch ? flingStart : offset;
    const double way = getLanding() - start;
    const double share = motion == Motion::Flinging && way != 0.0 ? (target - start) / way : 0.0;
    if (share <= 0.0 || share > kLongestLanding) {
        approach();
        return;
    }

    landing = true;
    flingDistance *= share;
    flingDuration *= share;
    flingFriction /= share;
}

// Content that already moves toward its place takes a softer spring than content at rest, so it slows down from its speed on instead of leaping ahead.
void Scroller::approach() noexcept {
    const double way = target - offset;
    const double rate = way != 0.0 ? velocity / way : 0.0;
    targetRate = rate > 0.0 ? std::max(rate, std::clamp(rate * 2.0, kFastBounceFriction, kSpring)) : kSpring;
    motion = Motion::Animating;
}

Scroller::FlingState Scroller::getFlingState(double startOffset, double startVelocity, double startTime, double seconds) const noexcept {
    if (physics == ScrollPhysics::Stretch) {
        const double time = startTime + seconds;
        const SplinePoint point = getSplinePoint(time / flingDuration);
        return {.offset = flingStart + flingDistance * point.position, .velocity = time < flingDuration ? flingDistance * point.slope / flingDuration : 0.0};
    }

    const double decay = std::exp(-flingFriction * seconds);
    return {.offset = startOffset + startVelocity * (1.0 - decay) / flingFriction, .velocity = startVelocity * decay};
}

// The moment of the crossing is found by halving the step, since the fling moves one way within it.
void Scroller::findCrossing(double startOffset, double startVelocity, double startTime, float seconds) noexcept {
    double inside = 0.0;
    double outside = seconds;
    for (int step = 0; step < 40; ++step) {
        const double middle = (inside + outside) * 0.5;
        const double reached = getFlingState(startOffset, startVelocity, startTime, middle).offset;
        if (reached == clamp(reached)) {
            inside = middle;
        } else {
            outside = middle;
        }
    }

    const double speed = getFlingState(startOffset, startVelocity, startTime, outside).velocity;
    handoff = Handoff{.velocity = speed, .late = static_cast<float>(seconds - outside)};
}

void Scroller::advanceFling(float seconds) noexcept {
    const double startOffset = offset;
    const double startVelocity = velocity;
    const double startTime = flingTime;
    flingTime += static_cast<double>(seconds);

    const FlingState state = getFlingState(startOffset, startVelocity, startTime, seconds);
    offset = state.offset;
    velocity = state.velocity;

    // A fling that reaches an end stops there when the content clamps, and otherwise carries its speed past the end into the spring that brings it back. A chained fling hands the speed it has at the end to the area around it.
    if (getOverscroll() != 0.0 && (isClamping() || chained)) {
        if (chained) {
            findCrossing(startOffset, startVelocity, startTime, seconds);
        }

        offset = clamp(offset);
        stop();
    } else if (getOverscroll() != 0.0) {
        motion = Motion::Returning;
        if (physics == ScrollPhysics::Stretch) {
            offset = clamp(offset);
            pullVelocity = velocity * kStretchImpact;
        }
    } else if (std::fabs(velocity) * pointsPerUnit < kStopSpeed) {
        if (landing) {
            approach();
        } else {
            stop();
        }
    }
}

void Scroller::animateTo(double value) noexcept {
    target = clamp(value);
    targetRate = kSpring;

    if (motion != Motion::Animating) {
        velocity = motion == Motion::Dragging ? 0.0 : velocity;
        motion = Motion::Animating;
    }
}

void Scroller::step(int direction) noexcept {
    animateTo(getDestination() + static_cast<double>(direction) * view * kStepShare);
}

void Scroller::turnPage(int direction) noexcept {
    jumpTo(getDestination() + static_cast<double>(direction) * view);
}

void Scroller::stop() noexcept {
    velocity = 0.0;
    target = clamp(offset);
    motion = Motion::Resting;
}

void Scroller::spring(double goal, double rate, float seconds) noexcept {
    const double time = seconds;
    const double distance = offset - goal;
    const double push = velocity + rate * distance;
    const double decay = std::exp(-rate * time);
    offset = goal + (distance + push * time) * decay;
    velocity = (push - rate * (distance + push * time)) * decay;

    if (std::fabs(offset - goal) < kSettleDistance && std::fabs(velocity) * pointsPerUnit < kStopSpeed) {
        offset = goal;
        velocity = 0.0;
        motion = Motion::Resting;
    }
}

// Stretched content relaxes by the pull that stretches it, whose spring is critically damped, and shows the little that the pull gives at each moment. A pull goes no further than the view, where its speed ends.
void Scroller::relax(float seconds) noexcept {
    const double edge = clamp(offset);
    const double before = unstretch(offset - edge);
    const double rate = pullVelocity + kStretchSpring * before;
    const double decay = std::exp(-kStretchSpring * static_cast<double>(seconds));
    const double after = (before + rate * static_cast<double>(seconds)) * decay;
    pullVelocity = (rate - kStretchSpring * (before + rate * static_cast<double>(seconds))) * decay;
    if (std::fabs(after) >= view) {
        pullVelocity = 0.0;
    }

    const bool settled = std::fabs(after) < kSettleDistance && std::fabs(pullVelocity) * pointsPerUnit < kStopSpeed;
    const bool arrived = settled || before * after < 0.0;
    offset = arrived ? edge : edge + stretch(after);
    velocity = 0.0;
    if (arrived) {
        motion = Motion::Resting;
    }
}

bool Scroller::update(float seconds) noexcept {
    const double before = offset;
    released = false;

    switch (motion) {
    case Motion::Flinging:
        advanceFling(std::max(0.0F, seconds + std::exchange(lag, 0.0F)));
        break;
    case Motion::Returning:
        if (physics == ScrollPhysics::Stretch) {
            relax(seconds);
        } else {
            spring(clamp(offset), kSpring, seconds);
        }

        break;
    case Motion::Animating:
        spring(target, targetRate, seconds);
        break;
    case Motion::Resting:
    case Motion::Dragging:
        break;
    }

    return offset != before;
}

} // namespace haylen::ui
