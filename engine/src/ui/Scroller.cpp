#include "ui/Scroller.hpp"

#include <algorithm>
#include <cmath>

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

// Content moves past an end the way a rubber band does: by the pull while the pull is short, and toward the length of the view as the pull grows. Content that clamps never moves past an end.
double Scroller::stretch(double pull) const noexcept {
    if (view <= 0.0 || isClamping()) {
        return 0.0;
    }

    const double elasticity = physics == ScrollPhysics::Stretch ? kStretchElasticity : kElasticity;
    return std::copysign(view * (1.0 - 1.0 / (std::fabs(pull) * elasticity / view + 1.0)), pull);
}

double Scroller::unstretch(double overscroll) const noexcept {
    if (view <= 0.0 || isClamping()) {
        return 0.0;
    }

    const double elasticity = physics == ScrollPhysics::Stretch ? kStretchElasticity : kElasticity;
    const double reach = std::min(std::fabs(overscroll), view * 0.999);
    return std::copysign(reach * view / (elasticity * (view - reach)), overscroll);
}

double Scroller::getSpring() const noexcept {
    return physics == ScrollPhysics::Stretch ? kStretchSpring : kSpring;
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
    offset = edge + stretch(reach - edge);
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

// Past an end the content moves by the slope of its stretch, which falls as the pull grows.
double Scroller::getFollowRate() const noexcept {
    const double overscroll = getOverscroll();
    if (overscroll == 0.0 || view <= 0.0) {
        return 1.0;
    }

    const double elasticity = physics == ScrollPhysics::Stretch ? kStretchElasticity : kElasticity;
    const double reach = std::fabs(unstretch(overscroll)) * elasticity / view + 1.0;
    return elasticity / (reach * reach);
}

// The speed follows the content, which moves less than the finger past an end, so a release there springs back without flinging further out.
void Scroller::drag(double delta, double speed) noexcept {
    motion = Motion::Dragging;
    pull(delta);
    velocity = speed * getFollowRate();
}

void Scroller::grab(double distance, double speed) noexcept {
    physics = fingerPhysics;
    drag(distance, speed);
}

void Scroller::follow(const Context::WheelScroll& wheel, double toward) noexcept {
    if (wheel.touched && motion == Motion::Flinging) {
        stop();
    }

    if (wheel.motion != Context::WheelScroll::Motion::None && motion != Motion::Dragging) {
        physics = wheelPhysics;
    }

    const double delta = toward * static_cast<double>(wheel.distance);
    switch (wheel.motion) {
    case Context::WheelScroll::Motion::Glide:
        animateTo((motion == Motion::Animating ? target : clamp(offset)) + delta);
        break;
    case Context::WheelScroll::Motion::Drag:
        drag(delta, toward * static_cast<double>(wheel.velocity));
        break;
    case Context::WheelScroll::Motion::Free:
        jumpTo(offset + delta);
        break;
    case Context::WheelScroll::Motion::None:
        break;
    }

    if (wheel.lifted && motion == Motion::Dragging) {
        release(toward * static_cast<double>(wheel.velocity));
    }
}

void Scroller::release(double speed) noexcept {
    velocity = speed * getFollowRate();
    if (getOverscroll() != 0.0) {
        motion = Motion::Returning;
    } else if (std::fabs(velocity) > kStopSpeed) {
        velocity = std::clamp(velocity, -kMaxSpeed, kMaxSpeed);
        fling();
    } else {
        stop();
    }
}

// A fling of `Stretch` reaches as far and lasts as long as its speed gives on the spline, whose start matches that speed.
void Scroller::fling() noexcept {
    motion = Motion::Flinging;
    if (physics != ScrollPhysics::Stretch) {
        return;
    }

    const double reach = std::log(kSplineInflexion * std::fabs(velocity) / kSplineFriction);
    const double exponent = kSplineDecelerationRate - 1.0;
    flingStart = offset;
    flingDistance = std::copysign(kSplineFriction * std::exp(kSplineDecelerationRate / exponent * reach), velocity);
    flingDuration = std::exp(reach / exponent);
    flingTime = 0.0;
}

void Scroller::advanceFling(float seconds) noexcept {
    if (physics == ScrollPhysics::Stretch) {
        flingTime += static_cast<double>(seconds);
        const SplinePoint point = getSplinePoint(flingTime / flingDuration);
        offset = flingStart + flingDistance * point.position;
        velocity = flingTime < flingDuration ? flingDistance * point.slope / flingDuration : 0.0;
    } else {
        const double friction = physics == ScrollPhysics::Clamp ? kFriction : (fast ? kFastBounceFriction : kBounceFriction);
        const double decay = std::exp(-friction * static_cast<double>(seconds));
        offset += velocity * (1.0 - decay) / friction;
        velocity *= decay;
    }

    // A fling that reaches an end stops there when the content clamps, and otherwise carries its speed past the end into the spring that brings it back.
    if (getOverscroll() != 0.0 && isClamping()) {
        offset = clamp(offset);
        stop();
    } else if (getOverscroll() != 0.0) {
        motion = Motion::Returning;
    } else if (std::fabs(velocity) < kStopSpeed) {
        stop();
    }
}

void Scroller::animateTo(double value) noexcept {
    target = clamp(value);

    if (motion != Motion::Animating) {
        velocity = motion == Motion::Dragging ? 0.0 : velocity;
        motion = Motion::Animating;
    }
}

void Scroller::stop() noexcept {
    velocity = 0.0;
    target = clamp(offset);
    motion = Motion::Resting;
}

void Scroller::spring(double goal, float seconds) noexcept {
    const double time = seconds;
    const double frequency = motion == Motion::Returning ? getSpring() : kSpring;
    const double distance = offset - goal;
    const double rate = velocity + frequency * distance;
    const double decay = std::exp(-frequency * time);
    offset = goal + (distance + rate * time) * decay;
    velocity = (rate - frequency * (distance + rate * time)) * decay;

    if (std::fabs(offset - goal) < kSettleDistance && std::fabs(velocity) < kStopSpeed) {
        offset = goal;
        velocity = 0.0;
        motion = Motion::Resting;
    }
}

bool Scroller::update(float seconds) noexcept {
    const double before = offset;

    switch (motion) {
    case Motion::Flinging:
        advanceFling(seconds);
        break;
    case Motion::Returning:
        spring(clamp(offset), seconds);
        break;
    case Motion::Animating:
        spring(target, seconds);
        break;
    case Motion::Resting:
    case Motion::Dragging:
        break;
    }

    return offset != before;
}

} // namespace haylen::ui
