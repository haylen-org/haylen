#include "audio/SoundGraphStream.hpp"

#include <algorithm>
#include <utility>

namespace haylen::audio {

Sound SoundGraphStream::makeSound(std::shared_ptr<SoundGraphState> state, std::size_t emitter, std::uint32_t streamRate) {
    // clang-format off
    return Sound::fromStreams([state = std::move(state), emitter, streamRate]() -> std::unique_ptr<Decoder::Stream> {
        return std::make_unique<SoundGraphStream>(state, emitter, streamRate);
    });
    // clang-format on
}

SoundGraphStream::SoundGraphStream(std::shared_ptr<SoundGraphState> value, std::size_t emitter, std::uint32_t streamRate) : state(std::move(value)), rate(streamRate), renderer(state->getSet(), emitter, streamRate) {}

std::uint64_t SoundGraphStream::read(std::span<float> target) {
    const std::size_t block = SoundGraphRenderer::kBlockFrames * renderer.getChannels();
    std::size_t written = 0;
    while (written < target.size() && !ended) {
        const std::span<float> part = target.subspan(written, std::min(block, target.size() - written));
        ended = !renderer.render(*state, part);
        written += ended ? 0 : part.size();
    }

    return written / renderer.getChannels();
}

} // namespace haylen::audio
