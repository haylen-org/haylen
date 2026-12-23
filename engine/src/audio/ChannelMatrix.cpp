#include "audio/ChannelMatrix.hpp"

#include <algorithm>

namespace haylen::audio {

// Four channels are the front and the back pair, and six are the front pair, the center, the low frequencies and the surround pair.
ChannelMatrix::ChannelMatrix(std::uint32_t from, std::uint32_t to, SoundGraph::ChannelInterpretation interpretation) : sources(from), targets(to), weights(std::size_t{from} * to, 0.0F) {
    static constexpr float kHalfPower = 0.7071068F;
    const bool speakers = interpretation == SoundGraph::ChannelInterpretation::Speakers;
    if (speakers && from == 1 && (to == 2 || to == 4)) {
        set(0, {1.0F, 1.0F});
    } else if (speakers && from == 1 && to == 6) {
        set(0, {0.0F, 0.0F, 1.0F});
    } else if (speakers && from == 2 && to == 1) {
        set(0, {0.5F});
        set(1, {0.5F});
    } else if (speakers && from == 4 && to == 1) {
        for (std::uint32_t channel = 0; channel < from; ++channel) {
            set(channel, {0.25F});
        }
    } else if (speakers && from == 4 && to == 2) {
        set(0, {0.5F, 0.0F});
        set(1, {0.0F, 0.5F});
        set(2, {0.5F, 0.0F});
        set(3, {0.0F, 0.5F});
    } else if (speakers && from == 4 && to == 6) {
        set(0, {1.0F});
        set(1, {0.0F, 1.0F});
        set(2, {0.0F, 0.0F, 0.0F, 0.0F, 1.0F});
        set(3, {0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F});
    } else if (speakers && from == 6 && to == 1) {
        set(0, {kHalfPower});
        set(1, {kHalfPower});
        set(2, {1.0F});
        set(4, {0.5F});
        set(5, {0.5F});
    } else if (speakers && from == 6 && to == 2) {
        set(0, {1.0F, 0.0F});
        set(1, {0.0F, 1.0F});
        set(2, {kHalfPower, kHalfPower});
        set(4, {kHalfPower, 0.0F});
        set(5, {0.0F, kHalfPower});
    } else if (speakers && from == 6 && to == 4) {
        set(0, {1.0F});
        set(1, {0.0F, 1.0F});
        set(2, {kHalfPower, kHalfPower});
        set(4, {0.0F, 0.0F, 1.0F});
        set(5, {0.0F, 0.0F, 0.0F, 1.0F});
    } else {
        for (std::uint32_t channel = 0; channel < std::min(from, to); ++channel) {
            at(channel, channel) = 1.0F;
        }
    }
}

void ChannelMatrix::set(std::uint32_t from, std::initializer_list<float> shares) {
    std::uint32_t to = 0;
    for (const float share : shares) {
        at(from, to) = share;
        ++to;
    }
}

ChannelMatrix ChannelMatrix::ofChannel(std::uint32_t channels, std::uint32_t from, const ChannelMatrix& matrix) {
    ChannelMatrix made;
    made.sources = channels;
    made.targets = matrix.targets;
    made.weights.assign(std::size_t{channels} * matrix.targets, 0.0F);
    for (std::uint32_t to = 0; from < channels && to < matrix.targets; ++to) {
        made.at(from, to) = matrix.at(0, to);
    }

    return made;
}

ChannelMatrix ChannelMatrix::intoChannel(const ChannelMatrix& matrix, std::uint32_t channels, std::uint32_t to) {
    ChannelMatrix made;
    made.sources = matrix.sources;
    made.targets = channels;
    made.weights.assign(std::size_t{matrix.sources} * channels, 0.0F);
    for (std::uint32_t from = 0; from < matrix.sources; ++from) {
        made.at(from, to) = matrix.at(from, 0);
    }

    return made;
}

void ChannelMatrix::add(std::span<const float> source, std::span<float> target) const noexcept {
    const std::size_t frames = source.size() / sources;
    for (std::uint32_t from = 0; from < sources; ++from) {
        for (std::uint32_t to = 0; to < targets; ++to) {
            const float share = at(from, to);
            if (share == 0.0F) {
                continue;
            }

            for (std::size_t frame = 0; frame < frames; ++frame) {
                target[frame * targets + to] += source[frame * sources + from] * share;
            }
        }
    }
}

} // namespace haylen::audio
