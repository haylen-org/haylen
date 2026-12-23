#include "3d/graphics/AirOptics3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

AirOptics3D::AirOptics3D(const lighting3d::Environment3D::Atmosphere& atmosphere) noexcept : gas(atmosphere.airScattering * atmosphere.airDensity), haze((atmosphere.hazeScattering + atmosphere.hazeAbsorption) * atmosphere.hazeDensity), ozone(atmosphere.ozoneAbsorption * atmosphere.ozoneDensity), gasHeight(atmosphere.airHeight), hazeHeight(atmosphere.hazeHeight), radius(atmosphere.planetRadius), top(atmosphere.thickness) {
    const math::Color ground = atmosphere.groundColor.getLinear();
    numbers = {
        pack(gas, 1.0F / atmosphere.airHeight), pack(atmosphere.hazeScattering * atmosphere.hazeDensity, 1.0F / atmosphere.hazeHeight), pack(haze, atmosphere.hazeAnisotropy), pack(ozone, atmosphere.planetRadius), pack({ground.r, ground.g, ground.b}, atmosphere.thickness),
    };
}

bool AirOptics3D::hasJumpedFrom(const AirOptics3D& before) const noexcept {
    for (std::size_t row = 0; row < numbers.size(); ++row) {
        for (std::size_t column = 0; column < numbers[row].size(); ++column) {
            const float now = numbers[row][column];
            const float then = before.numbers[row][column];
            if (std::abs(now - then) > SkyBodies3D::kJumpShare * std::max(std::abs(now), std::abs(then))) {
                return true;
            }
        }
    }

    return false;
}

double AirOptics3D::getHorizon(double height) const noexcept {
    return -std::sqrt(getRise(height)) / (radius + height);
}

math::Vec3 AirOptics3D::getThrough(double height, double climb) const noexcept {
    double from = height;
    double rising = std::max(climb, getHorizon(height));
    if (from > top) {
        const double along = (radius + from) * rising;
        const double above = getRise(from) - getRise(top);
        const double inside = along * along - above;
        if (rising >= 0.0 || inside <= 0.0) {
            return {1.0F, 1.0F, 1.0F};
        }

        rising = -std::sqrt(inside) / (radius + top);
        from = top;
    }

    const double along = (radius + from) * rising;
    const double meters = std::sqrt(std::max(along * along + getRise(top) - getRise(from), 0.0)) - along;
    double gasMeters = 0.0;
    double hazeMeters = 0.0;
    double ozoneMeters = 0.0;
    for (int index = 0; index < kSteps; ++index) {
        const double start = static_cast<double>(index) / kSteps;
        const double end = static_cast<double>(index + 1) / kSteps;
        const double size = meters * (end * end - start * start);
        const double place = meters * 0.5 * (end * end + start * start);
        const double square = getRise(from) + (2.0 * along + place) * place;
        const double reached = std::max(square / (std::sqrt(std::max(square + radius * radius, 0.0)) + radius), 0.0);
        gasMeters += std::exp(-reached / gasHeight) * size;
        hazeMeters += std::exp(-reached / hazeHeight) * size;
        ozoneMeters += std::max(1.0 - std::abs(reached - 25000.0) / 15000.0, 0.0) * size;
    }

    const math::Vec3 fade = gas * static_cast<float>(gasMeters) + haze * static_cast<float>(hazeMeters) + ozone * static_cast<float>(ozoneMeters);
    return {std::exp(-fade.x), std::exp(-fade.y), std::exp(-fade.z)};
}

math::Vec3 AirOptics3D::getArriving(double height, const SkyBodies3D::Body& body) const noexcept {
    const double reach = std::max(static_cast<double>(body.edge), 1e-4);
    const double share = std::clamp((static_cast<double>(body.toward.y) - getHorizon(height) + reach) / (2.0 * reach), 0.0, 1.0);
    return getThrough(height, body.toward.y) * static_cast<float>(share * share * (3.0 - 2.0 * share));
}

float AirOptics3D::getScale(const SkySight3D& sight) const noexcept {
    double scale = kSmallestScale;
    for (const SkyBodies3D::Body& body : {sight.bodies.sun, sight.bodies.moon}) {
        const double under = std::max(getDepth(sight.height, body), 0.0);
        const math::Vec3 shine = body.getShine();
        const double light = std::max({shine.x, shine.y, shine.z});
        scale = std::max(scale, light * std::pow(10.0, -under / kTwilightStep));
    }

    return static_cast<float>(scale);
}

float AirOptics3D::getDarkness(const SkySight3D& sight) const noexcept {
    return getNightfall(sight, kFirstStars, kWholeNight);
}

float AirOptics3D::getMoonShare(const SkySight3D& sight) const noexcept {
    return getNightfall(sight, static_cast<double>(sight.bodies.sun.edge), kFirstStars);
}

float AirOptics3D::getNightfall(const SkySight3D& sight, double from, double to) const noexcept {
    if (!sight.bodies.sun.shines()) {
        return 1.0F;
    }

    const double share = std::clamp((getDepth(sight.height, sight.bodies.sun) - from) / std::max(to - from, 1e-4), 0.0, 1.0);
    return static_cast<float>(share * share * (3.0 - 2.0 * share));
}

double AirOptics3D::getDepth(double height, const SkyBodies3D::Body& body) const noexcept {
    return std::asin(std::clamp(getHorizon(height), -1.0, 1.0)) - std::asin(std::clamp(static_cast<double>(body.toward.y), -1.0, 1.0));
}

// The square of the distance from a height to its horizon.
double AirOptics3D::getRise(double height) const noexcept {
    return height * (2.0 * radius + height);
}

std::array<float, 4> AirOptics3D::pack(math::Vec3 color, float last) noexcept {
    return {color.x, color.y, color.z, last};
}

} // namespace haylen::graphics3d
