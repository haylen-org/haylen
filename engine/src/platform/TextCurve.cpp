#include "haylen/platform/TextCurve.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::platform {

TextCurve TextCurve::uniform(float factor) noexcept {
    TextCurve curve;
    if (!(factor > 0.0F) || !std::isfinite(factor)) {
        return curve;
    }

    for (std::size_t family = 0; family < kFamilyCount; ++family) {
        for (std::size_t sample = 0; sample < kSampleSizes.size(); ++sample) {
            curve.sizes[family][sample] = kSampleSizes[sample] * factor;
        }
    }

    return curve;
}

std::optional<TextCurve::Family> TextCurve::familyFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kFamilyNames, name, &std::pair<std::string_view, Family>::first);
    return found != kFamilyNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view TextCurve::familyName(Family family) noexcept {
    return kFamilyNames[static_cast<std::size_t>(family)].first;
}

void TextCurve::setSize(Family family, std::size_t sample, float points) noexcept {
    sizes[static_cast<std::size_t>(family)][sample] = points > 0.0F && std::isfinite(points) ? points : kSampleSizes[sample];
}

float TextCurve::apply(Family family, float points) const noexcept {
    const std::array<float, kSampleSizes.size()>& scaled = sizes[static_cast<std::size_t>(family)];
    if (!(points > kSampleSizes.front())) {
        return points * scaled.front() / kSampleSizes.front();
    }

    if (points >= kSampleSizes.back()) {
        return points * scaled.back() / kSampleSizes.back();
    }

    const auto upper = std::ranges::upper_bound(kSampleSizes, points);
    const auto index = static_cast<std::size_t>(upper - kSampleSizes.begin());
    const float start = kSampleSizes[index - 1];
    const float share = (points - start) / (kSampleSizes[index] - start);
    return scaled[index - 1] + (scaled[index] - scaled[index - 1]) * share;
}

} // namespace haylen::platform
