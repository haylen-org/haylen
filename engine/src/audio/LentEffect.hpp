#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/audio/Effect.hpp"
#include "haylen/audio/EffectClient.hpp"
#include "haylen/audio/EffectProvider.hpp"

namespace haylen::audio {

// An effect of the engine lent through `haylen.audio.Effect`, such as a reverb that a script adds to a bus, which the mixer of the engine takes back as it is and a mixer of a plugin processes through the contract. A call of `process` with more frames than the format that prepared it allows processes the first of them only.
class LentEffect final : public EffectProvider {
  public:
    // Lends the effect and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static EffectClient lend(std::shared_ptr<Effect> effect);

    // Returns the effect of the engine behind a lent effect, or null for an effect of another implementation.
    [[nodiscard]] static std::shared_ptr<Effect> find(EffectClient effect) noexcept;

    void prepare(const EffectClient::Format& format) override;
    [[nodiscard]] std::span<const std::byte> process(std::span<const std::byte> input, std::uint32_t frames) noexcept override;
    [[nodiscard]] float getTail() noexcept override;
    void release() noexcept override;

  private:
    explicit LentEffect(std::shared_ptr<Effect> lent) noexcept;

    std::shared_ptr<Effect> effect;
    std::vector<float> output;
    std::uint32_t channels = 0;
    std::uint32_t maxFrames = 0;
};

} // namespace haylen::audio
