#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

#include "haylen/audio/SoundGraph.hpp"

namespace haylen::audio {

// The share of each channel of a sound that each channel of another count takes, one row of target channels for each source channel. Mono, stereo, four channels and 5.1 convert by their speakers, with the gains that browsers mix them by, and every other pair of counts channel by channel.
class ChannelMatrix final {
  public:
    ChannelMatrix() = default;
    ChannelMatrix(std::uint32_t from, std::uint32_t to, SoundGraph::ChannelInterpretation interpretation);

    // A matrix that hands the one channel of the source at `from` on as `matrix` takes a mono sound, for the output of a splitter.
    [[nodiscard]] static ChannelMatrix ofChannel(std::uint32_t channels, std::uint32_t from, const ChannelMatrix& matrix);

    // A matrix that mixes the source into the one channel at `to` as `matrix` makes it mono, for the input of a merger.
    [[nodiscard]] static ChannelMatrix intoChannel(const ChannelMatrix& matrix, std::uint32_t channels, std::uint32_t to);

    // Adds the frames of the source to those of the target.
    void add(std::span<const float> source, std::span<float> target) const noexcept;

  private:
    [[nodiscard]] float& at(std::uint32_t from, std::uint32_t to) {
        return weights[std::size_t{from} * targets + to];
    }
    [[nodiscard]] float at(std::uint32_t from, std::uint32_t to) const {
        return weights[std::size_t{from} * targets + to];
    }
    void set(std::uint32_t from, std::initializer_list<float> shares);

    std::uint32_t sources = 0;
    std::uint32_t targets = 0;
    std::vector<float> weights;
};

} // namespace haylen::audio
