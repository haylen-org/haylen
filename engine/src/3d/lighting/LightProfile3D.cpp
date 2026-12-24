#include "haylen/3d/lighting/LightProfile3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numeric>
#include <stdexcept>
#include <utility>

#include "3d/lighting/IesReader3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::lighting3d {

LightProfile3D LightProfile3D::fromIes(std::string_view text, std::string_view file) {
    IesReader3D::Profile read = IesReader3D::read(text, file, {.maxAngles = kMaxAngles, .maxValues = kMaxValues, .verticalSamples = kVerticalSamples, .horizontalSamples = kHorizontalSamples});
    const float solidAngle = findSolidAngle(read.samples);
    return LightProfile3D(std::make_shared<const State>(State{.peakIntensity = read.peakIntensity, .solidAngle = solidAngle, .samples = std::move(read.samples)}));
}

LightProfile3D LightProfile3D::fromSamples(float peakIntensity, std::vector<float> samples) {
    if (!std::isfinite(peakIntensity) || peakIntensity <= 0.0F) {
        throw std::invalid_argument("The peak intensity of a light profile must be a finite number of candela above 0.");
    }

    if (samples.size() != kSampleCount) {
        throw std::invalid_argument(std::format("A light profile holds {} shares, {} angles around its direction for each of {} angles from it, and not {}.", kSampleCount, kHorizontalSamples, kVerticalSamples, samples.size()));
    }

    const bool valid = std::ranges::all_of(samples, [](float share) { return share >= 0.0F && share <= 1.0F; });
    if (!valid || std::ranges::all_of(samples, [](float share) { return share == 0.0F; })) {
        throw std::invalid_argument("The shares of a light profile must be numbers from 0 to 1, one above 0 at least.");
    }

    const float solidAngle = findSolidAngle(samples);
    return LightProfile3D(std::make_shared<const State>(State{.peakIntensity = peakIntensity, .solidAngle = solidAngle, .samples = std::move(samples)}));
}

void LightProfile3D::describe(core::TypeBuilder<LightProfile3D>& type) {
    type.name("LightProfile3D");
    type.property<&LightProfile3D::getPeakIntensity>("peakIntensity").property<&LightProfile3D::getSolidAngle>("solidAngle");
}

float LightProfile3D::getPeakIntensity() const noexcept {
    return state->peakIntensity;
}

std::span<const float> LightProfile3D::getSamples() const noexcept {
    return state->samples;
}

float LightProfile3D::getSolidAngle() const noexcept {
    return state->solidAngle;
}

float LightProfile3D::sample(float vertical, float horizontal) const noexcept {
    const float row = std::clamp(vertical / math::Math::kPi, 0.0F, 1.0F) * static_cast<float>(kVerticalSamples - 1);
    const float turns = horizontal / (2.0F * math::Math::kPi);
    const float column = (turns - std::floor(turns)) * static_cast<float>(kHorizontalSamples);
    const auto top = std::min(static_cast<std::size_t>(row), kVerticalSamples - 2);
    const auto left = std::min(static_cast<std::size_t>(column), kHorizontalSamples - 1);
    const std::size_t right = (left + 1) % kHorizontalSamples;
    const float down = row - static_cast<float>(top);
    const float across = column - static_cast<float>(left);
    const std::vector<float>& samples = state->samples;
    const float upper = std::lerp(samples[(top * kHorizontalSamples) + left], samples[(top * kHorizontalSamples) + right], across);
    const float lower = std::lerp(samples[((top + 1) * kHorizontalSamples) + left], samples[((top + 1) * kHorizontalSamples) + right], across);
    return std::lerp(upper, lower, down);
}

float LightProfile3D::findSolidAngle(std::span<const float> samples) noexcept {
    // clang-format off
    const auto findMean = [samples](std::size_t row) {
        const std::span<const float> around = samples.subspan(row * kHorizontalSamples, kHorizontalSamples);
        return std::accumulate(around.begin(), around.end(), 0.0F) / static_cast<float>(kHorizontalSamples);
    };
    // clang-format on

    constexpr float kStep = math::Math::kPi / static_cast<float>(kVerticalSamples - 1);
    float sum = 0.0F;
    float upper = findMean(0);
    for (std::size_t row = 1; row < kVerticalSamples; ++row) {
        const float lower = findMean(row);
        const float band = std::cos(kStep * static_cast<float>(row - 1)) - std::cos(kStep * static_cast<float>(row));
        sum += (upper + lower) * 0.5F * band;
        upper = lower;
    }

    return sum * 2.0F * math::Math::kPi;
}

LightProfile3D::LightProfile3D(std::shared_ptr<const State> value) noexcept : state(std::move(value)) {}

} // namespace haylen::lighting3d
