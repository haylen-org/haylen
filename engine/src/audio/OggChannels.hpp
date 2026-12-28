#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace haylen::audio {

// The order of the speakers of an Ogg file, which Vorbis defines and Opus shares: the left, the center and the right in front, then the pairs behind them and the low frequencies last. The engine keeps the front pair first, then the center and the low frequencies, as `ChannelLayout` does.
class OggChannels final {
  public:
    // Returns the channel of the file that holds a channel of the engine. A file of more than eight channels, which the format gives no speakers, keeps its order.
    [[nodiscard]] static constexpr std::size_t toFile(std::size_t channel, std::size_t channels) noexcept {
        return channels <= kLargestLayout ? kOrders[channels][channel] : channel;
    }

  private:
    static constexpr std::size_t kLargestLayout = 8;

    // One row for each count of channels.
    static constexpr std::array<std::array<std::uint8_t, kLargestLayout>, kLargestLayout + 1> kOrders{{
        {},
        {0},
        {0, 1},
        {0, 2, 1},
        {0, 1, 2, 3},
        {0, 2, 1, 3, 4},
        {0, 2, 1, 5, 3, 4},
        {0, 2, 1, 6, 5, 3, 4},
        {0, 2, 1, 7, 5, 6, 3, 4},
    }};
};

} // namespace haylen::audio
