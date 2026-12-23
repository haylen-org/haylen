#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include "audio/SoundGraphRenderer.hpp"
#include "audio/SoundGraphState.hpp"
#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/Sound.hpp"

namespace haylen::audio {

// The sound of one emitter of a set of sound graphs as a stream that a voice plays, which the workers of the engine render ahead of the voice. It ends once nothing feeds the emitter any more and its delays rang out.
class SoundGraphStream final : public Decoder::Stream {
  public:
    // The seconds that a voice renders ahead, which a change of the state takes at most to be heard and which cover a frame thread that stalls for that long.
    static constexpr double kReadAhead = 0.2;

    // A sound whose voices each play the emitter as the state has it.
    [[nodiscard]] static Sound makeSound(std::shared_ptr<SoundGraphState> state, std::size_t emitter, std::uint32_t streamRate);

    SoundGraphStream(std::shared_ptr<SoundGraphState> value, std::size_t emitter, std::uint32_t streamRate);

    [[nodiscard]] std::uint32_t getChannels() const noexcept override {
        return renderer.getChannels();
    }
    [[nodiscard]] std::uint32_t getSampleRate() const noexcept override {
        return rate;
    }
    [[nodiscard]] std::uint64_t getLength() override {
        return 0;
    }
    [[nodiscard]] std::uint64_t read(std::span<float> target) override;

    // The stream plays from where its sources are, so it moves nowhere but to its own start.
    bool seek(std::uint64_t frame) override {
        return frame == 0;
    }
    [[nodiscard]] double getReadAhead() const noexcept override {
        return kReadAhead;
    }

  private:
    std::shared_ptr<SoundGraphState> state;
    std::uint32_t rate;
    SoundGraphRenderer renderer;
    bool ended = false;
};

} // namespace haylen::audio
