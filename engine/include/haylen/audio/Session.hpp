#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"

namespace haylen::audio {

// How the app shares sound with the system and other apps, which `haylen.json` sets in its `audio` object. The category is the audio session category of iOS and tvOS: ambient follows the silent switch and mixes with the audio of other apps, solo ambient follows the silent switch and silences other apps, and playback keeps playing with the silent switch on and in the background and silences other apps unless it mixes with them.
struct Session {
    enum class Category : std::uint8_t {
        Ambient,
        SoloAmbient,
        Playback,
    };

    Category category = Category::Ambient;

    // Lets the playback category play along with the audio of other apps. Ambient always mixes and solo ambient never does, so only playback accepts it.
    bool mixWithOthers = false;
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<haylen::audio::Session::Category> : EnumTable<haylen::audio::Session::Category> {
    static constexpr std::array<Entry, 3> kNames{{{"ambient", Value::Ambient}, {"soloAmbient", Value::SoloAmbient}, {"playback", Value::Playback}}};
};

} // namespace haylen::core
