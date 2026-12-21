#include "haylen/audio/ChannelLayout.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace haylen::audio {

ChannelLayout::ChannelLayout(Kind kind) : ChannelLayout(getSpeakers(kind)) {}

ChannelLayout::ChannelLayout(std::vector<Speaker> value) : speakers(std::move(value)) {
    if (speakers.empty()) {
        throw std::invalid_argument("A channel layout needs at least one speaker.");
    }

    for (std::size_t channel = 0; channel < speakers.size(); ++channel) {
        if (getAzimuth(speakers[channel])) {
            ring.push_back(channel);
        }
    }

    std::ranges::sort(ring, [this](std::size_t lhs, std::size_t rhs) { return *getAzimuth(speakers[lhs]) < *getAzimuth(speakers[rhs]); });
}

std::vector<ChannelLayout::Speaker> ChannelLayout::getSpeakers(Kind kind) {
    switch (kind) {
    case Kind::Mono:
        return {Speaker::Mono};
    case Kind::Stereo:
        return {Speaker::FrontLeft, Speaker::FrontRight};
    case Kind::Quad:
        return {Speaker::FrontLeft, Speaker::FrontRight, Speaker::BackLeft, Speaker::BackRight};
    case Kind::Surround51:
        return {Speaker::FrontLeft, Speaker::FrontRight, Speaker::FrontCenter, Speaker::LowFrequency, Speaker::SideLeft, Speaker::SideRight};
    case Kind::Surround71:
        return {Speaker::FrontLeft, Speaker::FrontRight, Speaker::FrontCenter, Speaker::LowFrequency, Speaker::BackLeft, Speaker::BackRight, Speaker::SideLeft, Speaker::SideRight};
    }

    return {Speaker::FrontLeft, Speaker::FrontRight};
}

std::optional<ChannelLayout::Kind> ChannelLayout::getKind() const {
    for (const Kind kind : core::EnumNames<Kind>::values()) {
        if (speakers == getSpeakers(kind)) {
            return kind;
        }
    }

    return std::nullopt;
}

std::optional<std::size_t> ChannelLayout::findSpeaker(Speaker speaker) const noexcept {
    const auto found = std::ranges::find(speakers, speaker);
    return found == speakers.end() ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(found - speakers.begin()));
}

std::optional<float> ChannelLayout::getAzimuth(Speaker speaker) noexcept {
    switch (speaker) {
    case Speaker::FrontLeft:
        return -kFrontAngle;
    case Speaker::FrontRight:
        return kFrontAngle;
    case Speaker::FrontCenter:
        return 0.0F;
    case Speaker::SideLeft:
        return -math::Math::radians(110.0F);
    case Speaker::SideRight:
        return math::Math::radians(110.0F);
    case Speaker::BackLeft:
        return -math::Math::radians(145.0F);
    case Speaker::BackRight:
        return math::Math::radians(145.0F);
    case Speaker::BackCenter:
        return math::Math::kPi;
    case Speaker::Mono:
    case Speaker::LowFrequency:
    case Speaker::Other:
        break;
    }

    return std::nullopt;
}

void ChannelLayout::pan(float azimuth, float spread, std::span<float> gains) const noexcept {
    std::ranges::fill(gains, 0.0F);
    if (ring.empty()) {
        return;
    }

    if (ring.size() == 1) {
        gains[ring.front()] = 1.0F;
        return;
    }

    panBetween(math::Math::wrapAngle(azimuth), gains);

    // The spread blends the power of the point with an even share of it on every placed speaker, so the loudness stays the same.
    const float share = std::clamp(spread, 0.0F, 1.0F);
    const float even = share / static_cast<float>(ring.size());
    for (const std::size_t channel : ring) {
        const float point = gains[channel];
        gains[channel] = std::sqrt((1.0F - share) * point * point + even);
    }
}

// The pair takes the gains of vector-based amplitude panning, which a gap of half a turn or more cannot solve, so a pair that far apart crosses by the sine law over its gap instead.
void ChannelLayout::panBetween(float azimuth, std::span<float> gains) const noexcept {
    std::size_t next = 0;
    while (next < ring.size() && *getAzimuth(speakers[ring[next]]) <= azimuth) {
        ++next;
    }

    const std::size_t first = ring[(next + ring.size() - 1) % ring.size()];
    const std::size_t second = ring[next % ring.size()];
    const float from = *getAzimuth(speakers[first]);
    float to = *getAzimuth(speakers[second]);
    float target = azimuth;
    if (to <= from) {
        to += math::Math::kTau;
    }

    if (target < from) {
        target += math::Math::kTau;
    }

    const float gap = to - from;
    float firstGain = 0.0F;
    float secondGain = 0.0F;
    if (gap < math::Math::kPi - 1.0e-3F) {
        const float determinant = std::sin(from - to);
        firstGain = std::sin(target - to) / determinant;
        secondGain = std::sin(from - target) / determinant;
    } else {
        const float position = std::clamp((target - from) / gap, 0.0F, 1.0F) * math::Math::kHalfPi;
        firstGain = std::cos(position);
        secondGain = std::sin(position);
    }

    firstGain = std::max(firstGain, 0.0F);
    secondGain = std::max(secondGain, 0.0F);
    const float power = std::sqrt(firstGain * firstGain + secondGain * secondGain);
    gains[first] = power > 0.0F ? firstGain / power : 0.0F;
    gains[second] = power > 0.0F ? secondGain / power : 0.0F;
}

} // namespace haylen::audio
