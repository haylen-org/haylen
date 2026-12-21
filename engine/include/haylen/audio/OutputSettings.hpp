#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::audio {

// How the audio output of an app trades latency for power, whether a limiter guards the `master` bus and the channel layout of the mix, which `haylen.json` sets in its `audio` object, where `auto` leaves the layout empty so the mix follows the layout that the output reports. Low latency plays a tap sooner with short periods of the device and the low latency mode of AAudio on Android, balanced is the default of the platform, and power saving plays with long periods that wake the processor less often.
struct OutputSettings {
    enum class Latency : std::uint8_t {
        Low,
        Balanced,
        PowerSaving,
    };

    Latency latency = Latency::Balanced;
    bool limiter = true;
    std::optional<ChannelLayout::Kind> channels{};
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<haylen::audio::OutputSettings::Latency> : EnumTable<haylen::audio::OutputSettings::Latency> {
    static constexpr std::array<Entry, 3> kNames{{{"low", Value::Low}, {"balanced", Value::Balanced}, {"powerSaving", Value::PowerSaving}}};
};

} // namespace haylen::core
