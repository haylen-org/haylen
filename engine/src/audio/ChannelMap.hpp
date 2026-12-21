#pragma once

#include <miniaudio.h>

#include <span>

#include "haylen/audio/ChannelLayout.hpp"

namespace haylen::audio {

// Converts the channel layouts of the mixer to the channel maps of the audio library and back.
class ChannelMap final {
  public:
    // Writes the channel position of every speaker of the layout into the map, which holds at least its channels.
    static void write(const ChannelLayout& layout, std::span<ma_channel> map) noexcept;

    // Returns the layout of the first channels of the map.
    [[nodiscard]] static ChannelLayout read(const ma_channel* map, ma_uint32 channels);

  private:
    [[nodiscard]] static ma_channel toChannel(ChannelLayout::Speaker speaker) noexcept;
    [[nodiscard]] static ChannelLayout::Speaker toSpeaker(ma_channel channel) noexcept;
};

} // namespace haylen::audio
