#include "audio/SphericalHead.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

namespace haylen::audio {

std::vector<HrtfSet::Response> SphericalHead::respond(std::uint32_t sampleRate) {
    const std::size_t length = getLength(sampleRate);
    std::vector<HrtfSet::Response> responses;
    for (int elevation = kLowestElevation; elevation <= 90; elevation += kStep) {
        // Straight up is one direction whatever the azimuth.
        const int first = elevation == 90 ? 0 : -180 + kStep;
        const int last = elevation == 90 ? 0 : 180;
        for (int azimuth = first; azimuth <= last; azimuth += kStep) {
            HrtfSet::Response& response = responses.emplace_back();
            response.azimuth = static_cast<float>(azimuth * std::numbers::pi / 180.0);
            response.elevation = static_cast<float>(elevation * std::numbers::pi / 180.0);
            response.left.resize(length);
            response.right.resize(length);
            respondEar(response.azimuth, response.elevation, -1.0, sampleRate, response.left);
            respondEar(response.azimuth, response.elevation, 1.0, sampleRate, response.right);
        }
    }

    return responses;
}

// The responses last long enough for the delay of the far ear and the echo of the shoulder, about 2.5 milliseconds.
std::size_t SphericalHead::getLength(std::uint32_t sampleRate) noexcept {
    const auto samples = static_cast<std::size_t>(std::ceil(static_cast<double>(sampleRate) * 0.0025));
    return std::max<std::size_t>(32, std::bit_ceil(samples));
}

// The ear on the side, -1 for the left and 1 for the right, hears the echoes of its outer ear and of the shoulder through the shadow of the head and after the time the sound takes around the head.
void SphericalHead::respondEar(double azimuth, double elevation, double side, std::uint32_t sampleRate, std::span<float> response) {
    const double rate = static_cast<double>(sampleRate);
    const double across = std::sin(azimuth) * std::cos(elevation);
    const double up = std::sin(elevation);
    const double ahead = std::cos(azimuth) * std::cos(elevation);

    // The angle between the sound and the axis of the ear, and the angle of the sound around that axis, 0 ahead, a right angle above and a straight one behind.
    const double fromEar = std::acos(std::clamp(side * across, -1.0, 1.0));
    const double lateral = std::numbers::pi / 2.0 - fromEar;
    const double around = std::atan2(up, ahead);

    std::vector<double> echoes(response.size(), 0.0);
    addImpulse(echoes, 0.0, 1.0);
    for (std::size_t echo = 0; echo < kPinnaGains.size(); ++echo) {
        const double delay = kPinnaSpans[echo] * std::cos(lateral / 2.0) * std::sin(kPinnaRates[echo] * (std::numbers::pi / 2.0 - around)) + kPinnaOffsets[echo];
        addImpulse(echoes, delay * rate / kPinnaSampleRate, kPinnaGains[echo]);
    }

    const double lateralDegrees = std::abs(lateral) * 180.0 / std::numbers::pi;
    const double elevationDegrees = elevation * 180.0 / std::numbers::pi;
    const double reach = (elevationDegrees - 80.0) * 180.0 / (180.0 + lateralDegrees);
    const double shoulder = kShoulderDelay * (180.0 - lateralDegrees) / 180.0 * (1.0 - 0.00004 * reach * reach);
    if (shoulder > 0.0) {
        addImpulse(echoes, shoulder * rate, kShoulderGain);
    }

    // The shadow of the head is a filter of one pole and one zero, whose gain of the highs follows the angle from the ear.
    const double shadow = (1.0 + kShadowMinimum / 2.0) + (1.0 - kShadowMinimum / 2.0) * std::cos(fromEar * 180.0 / kShadowAngle);
    const double corner = 2.0 * kSpeedOfSound / kRadius;
    const double warp = 2.0 * rate;
    const double b0 = (shadow * warp + corner) / (warp + corner);
    const double b1 = (corner - shadow * warp) / (warp + corner);
    const double a1 = (corner - warp) / (warp + corner);
    double previousInput = 0.0;
    double previousOutput = 0.0;
    for (double& sample : echoes) {
        const double input = sample;
        sample = b0 * input + b1 * previousInput - a1 * previousOutput;
        previousInput = input;
        previousOutput = sample;
    }

    // The sound reaches an ear that faces it before the center of the head and the other ear after, around the head.
    const double travel = fromEar < std::numbers::pi / 2.0 ? -std::cos(fromEar) : fromEar - std::numbers::pi / 2.0;
    const double delay = (travel + 1.0) * kRadius / kSpeedOfSound * rate + kLead;
    std::ranges::fill(response, 0.0F);
    for (std::size_t index = 0; index < echoes.size(); ++index) {
        const double at = static_cast<double>(index) + delay;
        const auto whole = static_cast<std::size_t>(at);
        const double fraction = at - static_cast<double>(whole);
        if (whole < response.size()) {
            response[whole] += static_cast<float>(echoes[index] * (1.0 - fraction));
        }

        if (whole + 1 < response.size()) {
            response[whole + 1] += static_cast<float>(echoes[index] * fraction);
        }
    }
}

// Adds an impulse at a fractional place, shared between the two samples around it.
void SphericalHead::addImpulse(std::span<double> response, double at, double gain) noexcept {
    if (at < 0.0) {
        return;
    }

    const auto whole = static_cast<std::size_t>(std::floor(at));
    const double fraction = at - static_cast<double>(whole);
    if (whole < response.size()) {
        response[whole] += gain * (1.0 - fraction);
    }

    if (whole + 1 < response.size()) {
        response[whole + 1] += gain * fraction;
    }
}

} // namespace haylen::audio
