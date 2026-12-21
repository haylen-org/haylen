#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/audio/HrtfSet.hpp"

namespace haylen::audio {

// The responses of a model of a spherical head of average size, for the set that `HrtfSet::generate` makes. Each ear hears the sound later and duller as the head stands between them, the outer ear adds short echoes whose delays change with the elevation and with front and back, and the shoulder adds a later echo that changes with the elevation, which together tell where a sound comes from.
class SphericalHead final {
  public:
    [[nodiscard]] static std::vector<HrtfSet::Response> respond(std::uint32_t sampleRate);

  private:
    // The radius of the head in meters and the speed of sound in meters per second.
    static constexpr double kRadius = HrtfSet::kHeadRadius;
    static constexpr double kSpeedOfSound = 343.0;

    // The head shadow lifts the highs by up to 6 decibels for an ear that faces the sound and lowers them most at 150 degrees from it.
    static constexpr double kShadowMinimum = 0.1;
    static constexpr double kShadowAngle = 150.0;

    // The echoes of the outer ear: their gains, and the terms of their delays in samples at 44100 hertz.
    static constexpr std::array<double, 5> kPinnaGains{0.5, -1.0, 0.5, -0.25, 0.25};
    static constexpr std::array<double, 5> kPinnaSpans{1.0, 5.0, 5.0, 5.0, 5.0};
    static constexpr std::array<double, 5> kPinnaOffsets{2.0, 4.0, 7.0, 11.0, 13.0};
    static constexpr std::array<double, 5> kPinnaRates{1.0, 0.5, 0.5, 0.5, 0.5};
    static constexpr double kPinnaSampleRate = 44100.0;

    // The echo of the shoulder: its gain and its longest delay in seconds.
    static constexpr double kShoulderGain = 0.25;
    static constexpr double kShoulderDelay = 0.0012;

    // The samples that the response of an ear keeps before its sound arrives.
    static constexpr double kLead = 4.0;

    // The grid of directions in degrees.
    static constexpr int kStep = 10;
    static constexpr int kLowestElevation = -40;

    [[nodiscard]] static std::size_t getLength(std::uint32_t sampleRate) noexcept;
    static void respondEar(double azimuth, double elevation, double side, std::uint32_t sampleRate, std::span<float> response);
    static void addImpulse(std::span<double> response, double at, double gain) noexcept;
};

} // namespace haylen::audio
