#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::audio {

// The speakers that a mix plays to, one for each channel in the order of the channels. The named layouts keep the standard order of their channels, mono, stereo with the front left and right, quad with the back pair after them, 5.1 with the center, the low-frequency channel and the side pair, and 7.1 with the back pair before the side pair. Each speaker but the low-frequency channel stands at a fixed azimuth around the listener, 0 ahead and growing to the right: the front pair at 30 degrees, the side pair at 110, the back pair at 145 and the back center behind.
class ChannelLayout final {
  public:
    enum class Kind : std::uint8_t {
        Mono,
        Stereo,
        Quad,
        Surround51,
        Surround71,
    };

    enum class Speaker : std::uint8_t {
        Mono,
        FrontLeft,
        FrontRight,
        FrontCenter,
        LowFrequency,
        BackLeft,
        BackRight,
        BackCenter,
        SideLeft,
        SideRight,
        Other,
    };

    // The azimuth of the front pair, which a pan of 1 reaches on a layout that places sounds around the listener.
    static constexpr float kFrontAngle = math::Math::kPi / 6.0F;

    ChannelLayout() : ChannelLayout(Kind::Stereo) {}
    explicit ChannelLayout(Kind kind);

    // Throws `std::invalid_argument` for a layout without speakers.
    explicit ChannelLayout(std::vector<Speaker> value);

    [[nodiscard]] std::uint32_t getChannels() const noexcept {
        return static_cast<std::uint32_t>(speakers.size());
    }
    [[nodiscard]] const std::vector<Speaker>& getSpeakers() const noexcept {
        return speakers;
    }

    // Returns the named layout with the same speakers in the same order, or nothing for another layout, such as one that an output reports.
    [[nodiscard]] std::optional<Kind> getKind() const;

    // Returns the channel of the speaker, or nothing when the layout lacks it.
    [[nodiscard]] std::optional<std::size_t> findSpeaker(Speaker speaker) const noexcept;

    // Tells whether the mix places sounds among the speakers by their direction, which every layout of more than two channels does, while stereo pans as a balance and mono does not pan.
    [[nodiscard]] bool isSurround() const noexcept {
        return speakers.size() > 2;
    }

    // Fills one gain for each channel that places a sound at the azimuth in radians, by constant power between the two speakers around it, and spreads it evenly over every placed speaker as the spread grows from 0 to 1. The low-frequency channel and the speakers without a place get 0, and a layout with one placed speaker plays everything through it.
    void pan(float azimuth, float spread, std::span<float> gains) const noexcept;

    // Returns the azimuth of a speaker in radians, or nothing for the low-frequency channel, mono and the speakers without a place.
    [[nodiscard]] static std::optional<float> getAzimuth(Speaker speaker) noexcept;

    friend bool operator==(const ChannelLayout& lhs, const ChannelLayout& rhs) noexcept {
        return lhs.speakers == rhs.speakers;
    }

  private:
    [[nodiscard]] static std::vector<Speaker> getSpeakers(Kind kind);

    // Fills the gains of the two speakers around the azimuth.
    void panBetween(float azimuth, std::span<float> gains) const noexcept;

    std::vector<Speaker> speakers;

    // The channels of the speakers with a place, sorted by their azimuth.
    std::vector<std::size_t> ring;
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<haylen::audio::ChannelLayout::Kind> : EnumTable<haylen::audio::ChannelLayout::Kind> {
    static constexpr std::array<Entry, 5> kNames{{{"mono", Value::Mono}, {"stereo", Value::Stereo}, {"quad", Value::Quad}, {"surround51", Value::Surround51}, {"surround71", Value::Surround71}}};
};

template <> struct EnumNames<haylen::audio::ChannelLayout::Speaker> : EnumTable<haylen::audio::ChannelLayout::Speaker> {
    static constexpr std::array<Entry, 11> kNames{{{"mono", Value::Mono}, {"frontLeft", Value::FrontLeft}, {"frontRight", Value::FrontRight}, {"frontCenter", Value::FrontCenter}, {"lowFrequency", Value::LowFrequency}, {"backLeft", Value::BackLeft}, {"backRight", Value::BackRight}, {"backCenter", Value::BackCenter}, {"sideLeft", Value::SideLeft}, {"sideRight", Value::SideRight}, {"other", Value::Other}}};
};

} // namespace haylen::core
