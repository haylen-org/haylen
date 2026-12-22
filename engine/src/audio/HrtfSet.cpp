#include "haylen/audio/HrtfSet.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include "audio/HrtfFile.hpp"
#include "audio/SphericalHead.hpp"

namespace haylen::audio {

HrtfSet::HrtfSet(std::uint32_t rate, std::vector<Response> responses) : sampleRate(rate) {
    if (rate < kMinSampleRate || rate > kMaxSampleRate) {
        throw std::invalid_argument("The responses of a head need a sample rate from 8000 to 384000 hertz, not " + std::to_string(rate) + ".");
    }

    if (responses.empty() || responses.size() > kMaxResponses) {
        throw std::invalid_argument("The responses of a head need from 1 to 16384 directions, not " + std::to_string(responses.size()) + ".");
    }

    length = responses.front().left.size();
    if (length == 0 || length > kMaxLength) {
        throw std::invalid_argument("The response of each ear needs from 1 to 2048 samples, not " + std::to_string(length) + ".");
    }

    directions.reserve(responses.size());
    delays.reserve(responses.size());
    samples.reserve(responses.size() * length * 2);
    for (const Response& response : responses) {
        addResponse(response);
    }

    // The direction nearest to ahead plays as loud as the sound itself in each ear, on average.
    const auto ahead = static_cast<std::size_t>(std::distance(directions.begin(), std::ranges::max_element(directions, {}, &Direction::z)));
    const std::span<const float> front(samples.data() + ahead * length * 2, length * 2);
    double energy = 0.0;
    for (const float sample : front) {
        energy += static_cast<double>(sample) * static_cast<double>(sample);
    }

    const auto scale = static_cast<float>(1.0 / std::sqrt(energy / 2.0));
    for (float& sample : samples) {
        sample *= scale;
    }

    file = HrtfFile::encode(rate, responses);
}

HrtfSet HrtfSet::decode(std::span<const std::byte> bytes, std::string_view name) {
    const std::span<const std::uint8_t> data(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    return HrtfFile::decode(data, name);
}

HrtfSet HrtfSet::generate(std::uint32_t rate) {
    return HrtfSet(rate, SphericalHead::respond(rate));
}

void HrtfSet::addResponse(const Response& response) {
    if (response.left.size() != length || response.right.size() != length) {
        throw std::invalid_argument("The responses of both ears of every direction need the same count of samples, " + std::to_string(length) + ".");
    }

    if (!std::isfinite(response.azimuth) || !std::isfinite(response.elevation)) {
        throw std::invalid_argument("The direction of a response of a head needs a finite azimuth and elevation.");
    }

    const auto finite = [](float sample) { return std::isfinite(sample); };
    const auto silent = [](float sample) { return sample == 0.0F; };
    if (!std::ranges::all_of(response.left, finite) || !std::ranges::all_of(response.right, finite)) {
        throw std::invalid_argument("A response of a head holds a sample that is not a finite number.");
    }

    if (std::ranges::all_of(response.left, silent) && std::ranges::all_of(response.right, silent)) {
        throw std::invalid_argument("A response of a head is silent in both ears.");
    }

    directions.push_back(toDirection(response.azimuth, response.elevation));
    delays.push_back({.left = static_cast<float>(align(response.left)), .right = static_cast<float>(align(response.right))});
}

// Keeps the response from its onset on, followed by silence, and returns the onset.
std::size_t HrtfSet::align(std::span<const float> response) {
    const std::size_t onset = findOnset(response);
    samples.insert(samples.end(), response.begin() + static_cast<std::ptrdiff_t>(onset), response.end());
    samples.insert(samples.end(), onset, 0.0F);
    return onset;
}

HrtfSet::Direction HrtfSet::toDirection(float azimuth, float elevation) noexcept {
    const float level = std::cos(elevation);
    return {.x = std::sin(azimuth) * level, .y = std::sin(elevation), .z = std::cos(azimuth) * level};
}

// The sound arrives where the response first reaches a tenth of its peak, and a silent ear arrives at once.
std::size_t HrtfSet::findOnset(std::span<const float> response) noexcept {
    float peak = 0.0F;
    for (const float sample : response) {
        peak = std::max(peak, std::abs(sample));
    }

    if (peak == 0.0F) {
        return 0;
    }

    const auto first = std::ranges::find_if(response, [peak](float sample) { return std::abs(sample) >= peak * 0.1F; });
    const auto index = static_cast<std::size_t>(std::distance(response.begin(), first));
    return index > kLead ? index - kLead : 0;
}

// The nearest directions weigh by the inverse of their angle to the direction, and a measured direction takes its own responses alone.
HrtfSet::Delays HrtfSet::interpolate(float azimuth, float elevation, std::span<float> left, std::span<float> right) const noexcept {
    const Direction target = toDirection(azimuth, elevation);
    std::array<std::size_t, kNearest> nearest{};
    std::array<float, kNearest> cosines{};
    cosines.fill(-std::numeric_limits<float>::infinity());
    for (std::size_t index = 0; index < directions.size(); ++index) {
        const Direction& direction = directions[index];
        float cosine = direction.x * target.x + direction.y * target.y + direction.z * target.z;
        std::size_t candidate = index;
        for (std::size_t slot = 0; slot < kNearest; ++slot) {
            if (cosine > cosines[slot]) {
                std::swap(cosine, cosines[slot]);
                std::swap(candidate, nearest[slot]);
            }
        }
    }

    const std::size_t count = std::min(kNearest, directions.size());
    std::array<float, kNearest> weights{};
    float total = 0.0F;
    if (std::acos(std::clamp(cosines[0], -1.0F, 1.0F)) < kSameAngle) {
        weights[0] = 1.0F;
        total = 1.0F;
    } else {
        for (std::size_t slot = 0; slot < count; ++slot) {
            weights[slot] = 1.0F / std::acos(std::clamp(cosines[slot], -1.0F, 1.0F));
            total += weights[slot];
        }
    }

    std::ranges::fill(left, 0.0F);
    std::ranges::fill(right, 0.0F);
    Delays result;
    for (std::size_t slot = 0; slot < count; ++slot) {
        const float weight = weights[slot] / total;
        if (weight == 0.0F) {
            continue;
        }

        const float* response = samples.data() + nearest[slot] * length * 2;
        for (std::size_t sample = 0; sample < length; ++sample) {
            left[sample] += weight * response[sample];
            right[sample] += weight * response[length + sample];
        }

        result.left += weight * delays[nearest[slot]].left;
        result.right += weight * delays[nearest[slot]].right;
    }

    return result;
}

} // namespace haylen::audio
