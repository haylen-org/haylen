#pragma once

#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// A moment of a day at a place of a planet like the Earth, which answers where its sun, its moon and its stars stand. All three follow the one turn of the planet, so the stars turn around a pole as high as the latitude, and the moon stands among them where its age puts it against the sun. The east lies along the positive x axis and the north along the negative z axis. The moment reads no clock and changes nothing, so an app with a clock of its own hands it the hour.
class TimeOfDay3D final {
  public:
    // The hour is the time of the sun, which stands highest at 12, from 0 to 24, and an hour past the end of the day belongs to a day after it. The day counts from 1 at the first of January, and the days past the end of a year run on into the next one. The latitude goes from the south pole at -pi / 2 to the north pole at pi / 2, and the north turns from the negative z axis toward the positive x axis, both in radians. The age of the moon counts the days since the new moon as the day starts.
    struct Options {
        float hour = 12.0F;
        float day = 80.0F;
        float latitude = 0.7F;
        float north = 0.0F;
        float moonAge = 14.0F;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // The days from a new moon to the next one.
    static constexpr double kMoonCycle = 29.530588;

    // Throws `std::invalid_argument` for a number that is not finite and a latitude past a pole.
    explicit TimeOfDay3D(const Options& options);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The unit directions that the light of the sun and of the moon travels along, as the `direction` of a directional light takes them. A light that travels upward stands under the horizon.
    [[nodiscard]] math::Vec3 getSunDirection() const;
    [[nodiscard]] math::Vec3 getMoonDirection() const;

    // The turn of the stars, as the rotation of an environment takes it, whose y axis points at the pole that the stars turn around.
    [[nodiscard]] math::Quat getStarRotation() const;

    friend bool operator==(const TimeOfDay3D&, const TimeOfDay3D&) = default;

  private:
    // The days of a year, the day on which the sun crosses the equator northward, the tilt of the axis of the planet and the tilt of the path of the moon, both in radians.
    static constexpr double kYear = 365.2422;
    static constexpr double kEquinox = 80.0;
    static constexpr double kTilt = 0.4090928042;
    static constexpr double kMoonTilt = 0.0897972;

    // How far the sun went along its path among the stars since the equinox, in radians.
    [[nodiscard]] double getSunLongitude() const noexcept;

    // The direction from the planet toward a point beside the path of the sun, by its angle along the path and off it, among stars whose pole lies along the y axis.
    [[nodiscard]] static math::Vec3 getAmongStars(double longitude, double latitude) noexcept;

    Options options;
};

} // namespace haylen::lighting3d
