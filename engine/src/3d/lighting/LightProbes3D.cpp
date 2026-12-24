#include "haylen/3d/lighting/LightProbes3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::lighting3d {

LightProbes3D::LightProbes3D(Options options) {
    checkCounts(options.counts);
    const auto count = static_cast<std::size_t>(options.counts[0] * options.counts[1] * options.counts[2]);
    if (options.harmonics.size() != count) {
        throw std::invalid_argument(std::format("A grid of {} by {} by {} probes takes the light of {} probes, not of {}.", options.counts[0], options.counts[1], options.counts[2], count, options.harmonics.size()));
    }

    if (options.weights.empty()) {
        options.weights.assign(count, 1.0F);
    }

    if (options.weights.size() != count) {
        throw std::invalid_argument(std::format("A grid of {} probes takes one weight for each of them, not {}.", count, options.weights.size()));
    }

    if (!std::ranges::all_of(options.harmonics, &LightHarmonics3D::isFinite)) {
        throw std::invalid_argument("The light of the probes of a grid must hold finite numbers.");
    }

    if (!std::ranges::all_of(options.weights, [](float weight) { return weight >= 0.0F && weight <= 1.0F; })) {
        throw std::invalid_argument("The weights of the probes of a grid must be from 0 to 1.");
    }

    state = std::make_shared<const Options>(std::move(options));
}

void LightProbes3D::checkCounts(const std::array<int, 3>& counts) {
    if (!std::ranges::all_of(counts, [](int count) { return count >= kMinCount && count <= kMaxCount; })) {
        throw std::invalid_argument(std::format("A grid of light probes holds from {} to {} probes along each axis.", kMinCount, kMaxCount));
    }

    if (counts[0] * counts[1] * counts[2] > kMaxProbes) {
        throw std::invalid_argument(std::format("A grid of light probes holds at most {} probes.", kMaxProbes));
    }
}

std::array<int, 3> LightProbes3D::readCounts(math::Vec3 value) {
    // clang-format off
    const auto read = [](float count) {
        if (!(count >= static_cast<float>(kMinCount) && count <= static_cast<float>(kMaxCount)) || count != std::floor(count)) {
            throw std::invalid_argument(std::format("The counts of the probes of a grid must be whole numbers from {} to {}.", kMinCount, kMaxCount));
        }

        return static_cast<int>(count);
    };
    // clang-format on

    const std::array<int, 3> counts{read(value.x), read(value.y), read(value.z)};
    checkCounts(counts);
    return counts;
}

LightHarmonics3D LightProbes3D::sample(math::Vec3 place) const {
    LightHarmonics3D light;
    const float total = gather(place, light);
    LightHarmonics3D blended;
    if (total > 0.0F) {
        blended.add(light, 1.0F / total);
    }

    return blended;
}

bool LightProbes3D::isLit(math::Vec3 place) const {
    LightHarmonics3D light;
    return gather(place, light) >= kLeastWeight;
}

float LightProbes3D::gather(math::Vec3 place, LightHarmonics3D& light) const {
    if (!place.isFinite()) {
        throw std::invalid_argument("The place in a grid of light probes must hold finite numbers.");
    }

    // clang-format off
    const auto locate = [](float value, int count) {
        const float cell = std::clamp(value, 0.0F, 1.0F) * static_cast<float>(count - 1);
        const int first = std::min(static_cast<int>(cell), count - 2);
        return std::pair(first, cell - static_cast<float>(first));
    };
    // clang-format on

    const std::array<std::pair<int, float>, 3> cells{locate(place.x, state->counts[0]), locate(place.y, state->counts[1]), locate(place.z, state->counts[2])};
    float total = 0.0F;
    for (std::size_t corner = 0; corner < 8; ++corner) {
        std::array<int, 3> probe{};
        float share = 1.0F;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const bool far = ((corner >> axis) & 1U) != 0;
            probe[axis] = cells[axis].first + (far ? 1 : 0);
            share *= far ? cells[axis].second : 1.0F - cells[axis].second;
        }

        const std::size_t index = getIndex(state->counts, probe[0], probe[1], probe[2]);
        light.add(state->harmonics[index], share * state->weights[index]);
        total += share * state->weights[index];
    }

    return total;
}

void LightProbes3D::describe(core::TypeBuilder<LightProbes3D>& type) {
    type.name("LightProbes3D");
}

} // namespace haylen::lighting3d
