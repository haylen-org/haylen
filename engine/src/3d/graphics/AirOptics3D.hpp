#pragma once

#include <array>

#include "3d/graphics/SkySight3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The air of an atmosphere on the CPU, which works out what the air leaves of the light of the sun and the moon, as `haylen/3d/air3d.glsl` of the shader library does for the tables of the sky.
class AirOptics3D final {
  public:
    // The five vectors of the air as `haylen_air` of the shader library reads them.
    using Numbers = std::array<std::array<float, 4>, 5>;

    explicit AirOptics3D(const lighting3d::Environment3D::Atmosphere& atmosphere) noexcept;

    [[nodiscard]] const Numbers& getNumbers() const noexcept {
        return numbers;
    }

    // Whether a number of the air changed by more than `SkyBodies3D::kJumpShare` of itself since the air of a moment before.
    [[nodiscard]] bool hasJumpedFrom(const AirOptics3D& before) const noexcept;

    // How far a direction that looks at the horizon from a height climbs in each meter, 0 at the sea level and below 0 above it.
    [[nodiscard]] double getHorizon(double height) const noexcept;

    // The share of linear red, green and blue that the air lets through on the way from outside to a height, along a direction that climbs by a share of each meter there. A direction under the horizon counts as the horizon.
    [[nodiscard]] math::Vec3 getThrough(double height, double climb) const noexcept;

    // The share of the light of a body that reaches an eye at a height, whose disk the horizon hides in part or whole.
    [[nodiscard]] math::Vec3 getArriving(double height, const SkyBodies3D::Body& body) const noexcept;

    // The light by which the tables divide the sky of a sight, so that the sky of a sun of a hundred thousand lux and the one of a moon of a quarter of a lux both fit half floats: the light of the brighter body, which falls tenfold for every `kTwilightStep` that the body stands under the horizon, as twilight does.
    [[nodiscard]] float getScale(const SkySight3D& sight) const noexcept;

    // How much of the stars the twilight of a sight lets an eye see, from 0 while the sun stands less than four degrees under the horizon to 1 once it stands twelve degrees under it. A world without a sun shows every star.
    [[nodiscard]] float getDarkness(const SkySight3D& sight) const noexcept;

    // How much of the light of the moon the surfaces of a world take, from 0 while any light of the sun arrives to 1 once the sun stands four degrees under the horizon. Daylight drowns the moon, and only one of the two lights the world at a time, so the cascades of the shadows go from one to the other where both are dark. A world without a sun takes all of it.
    [[nodiscard]] float getMoonShare(const SkySight3D& sight) const noexcept;

  private:
    // The steps of the integral along a ray, which grow away from the eye.
    static constexpr int kSteps = 64;

    // The angle of three degrees, and the smallest light that a sky is divided by.
    static constexpr double kTwilightStep = 0.05235987755982989;
    static constexpr double kSmallestScale = 1e-7;

    // How far the sun stands under the horizon in radians as the first stars show and as the night is whole.
    static constexpr double kFirstStars = 0.06981317007977318;
    static constexpr double kWholeNight = 0.20943951023931953;

    // How far the sun sank from one angle under the horizon to another, as a smooth share from 0 to 1, which is 1 for a sight without a sun.
    [[nodiscard]] float getNightfall(const SkySight3D& sight, double from, double to) const noexcept;

    // How far a body stands under the horizon of a height in radians, below 0 for a body over it.
    [[nodiscard]] double getDepth(double height, const SkyBodies3D::Body& body) const noexcept;
    [[nodiscard]] double getRise(double height) const noexcept;
    [[nodiscard]] static std::array<float, 4> pack(math::Vec3 color, float last) noexcept;

    math::Vec3 gas;
    math::Vec3 haze;
    math::Vec3 ozone;
    double gasHeight;
    double hazeHeight;
    double radius;
    double top;
    Numbers numbers;
};

} // namespace haylen::graphics3d
