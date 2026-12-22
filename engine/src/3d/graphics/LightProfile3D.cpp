#include "haylen/3d/graphics/LightProfile3D.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "3d/graphics/IesReader3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

LightProfile3D LightProfile3D::fromIes(std::string_view text, std::string_view file) {
    IesReader3D::Profile read = IesReader3D::read(text, file, {.maxAngles = kMaxAngles, .maxValues = kMaxValues, .verticalSamples = kVerticalSamples, .horizontalSamples = kHorizontalSamples});
    return LightProfile3D(std::make_shared<const State>(State{.peakIntensity = read.peakIntensity, .samples = std::move(read.samples)}));
}

float LightProfile3D::getPeakIntensity() const noexcept {
    return state->peakIntensity;
}

std::span<const float> LightProfile3D::getSamples() const noexcept {
    return state->samples;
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

LightProfile3D::LightProfile3D(std::shared_ptr<const State> value) noexcept : state(std::move(value)) {}

} // namespace haylen::graphics3d
