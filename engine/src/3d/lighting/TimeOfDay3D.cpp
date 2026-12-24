#include "haylen/3d/lighting/TimeOfDay3D.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <stdexcept>

#include "haylen/math/AngleLimit.hpp"

namespace haylen::lighting3d {

TimeOfDay3D::TimeOfDay3D(const Options& moment) : options(moment) {
    const std::initializer_list<float> numbers{options.hour, options.day, options.latitude, options.north, options.moonAge};
    if (!std::ranges::all_of(numbers, [](float number) { return std::isfinite(number); })) {
        throw std::invalid_argument("A time of day takes finite numbers.");
    }

    if (!math::AngleLimit::quarterTurn().holdsEitherWay(options.latitude)) {
        throw std::invalid_argument("The latitude of a time of day must be from -pi / 2, the south pole, to pi / 2, the north pole.");
    }

    options.latitude = math::AngleLimit::quarterTurn().toExact(options.latitude);
}

math::Vec3 TimeOfDay3D::getSunDirection() const {
    return -getStarRotation().rotate(getAmongStars(getSunLongitude(), 0.0));
}

// The path of a real moon crosses the path of the sun at places that wander through the years, where a new moon hides the sun. This moon crosses it at its half moons, so a new moon always passes beside the sun.
math::Vec3 TimeOfDay3D::getMoonDirection() const {
    const double age = (static_cast<double>(options.moonAge) + static_cast<double>(options.hour) / 24.0) / kMoonCycle * 2.0 * std::numbers::pi;
    return -getStarRotation().rotate(getAmongStars(getSunLongitude() + age, kMoonTilt * std::cos(age)));
}

// The planet turns so that the sun stands over the meridian of the place at noon, then the pole leans to its height over the northern horizon and the north takes its place in the world.
math::Quat TimeOfDay3D::getStarRotation() const {
    const double longitude = getSunLongitude();
    const double ascension = std::atan2(std::sin(longitude) * std::cos(kTilt), std::cos(longitude));
    const double turn = (static_cast<double>(options.hour) - 12.0) / 12.0 * std::numbers::pi + ascension + std::numbers::pi * 0.5;
    const auto spin = static_cast<float>(std::remainder(turn, 2.0 * std::numbers::pi));
    const math::Quat place = math::Quat::fromEuler({options.latitude - std::numbers::pi_v<float> * 0.5F, -options.north, 0.0F}, math::Quat::EulerOrder::Yxz);
    return (place * math::Quat::fromAxisAngle(math::Vec3::up(), -spin)).getNormalized();
}

double TimeOfDay3D::getSunLongitude() const noexcept {
    return (static_cast<double>(options.day) + static_cast<double>(options.hour) / 24.0 - kEquinox) / kYear * 2.0 * std::numbers::pi;
}

math::Vec3 TimeOfDay3D::getAmongStars(double longitude, double latitude) noexcept {
    const double along = std::cos(longitude) * std::cos(latitude);
    const double beside = std::sin(longitude) * std::cos(latitude);
    const double off = std::sin(latitude);
    const double pole = beside * std::sin(kTilt) + off * std::cos(kTilt);
    const double across = beside * std::cos(kTilt) - off * std::sin(kTilt);
    return {static_cast<float>(along), static_cast<float>(pole), static_cast<float>(-across)};
}

} // namespace haylen::lighting3d
