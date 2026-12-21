#pragma once

#include <atomic>
#include <cstdint>

#include "haylen/audio/Effect.hpp"
#include "haylen/audio/EffectClient.hpp"

namespace haylen::audio {

// An effect that a plugin writes through `haylen.audio.Effect`, which the mixer processes like any other in blocks of at most `kMaxFrames` frames and releases as it ends.
class ContractEffect final : public Effect {
  public:
    static constexpr std::uint32_t kMaxFrames = 1024;

    explicit ContractEffect(EffectClient effect) noexcept;
    ~ContractEffect() override;

    ContractEffect(const ContractEffect&) = delete;
    ContractEffect& operator=(const ContractEffect&) = delete;

    [[nodiscard]] float getTail() const noexcept override;

    // Returns the client that the effect calls, by which the mixer of the contract knows it again.
    [[nodiscard]] const EffectClient& getClient() const noexcept {
        return client;
    }

    // Tells once whether the effect answered a block of another size than it received since the last call, which left that block silent.
    [[nodiscard]] bool takeWrongBlock() noexcept;

  private:
    void prepare(std::uint32_t sampleRate, std::uint32_t channels) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    EffectClient client;
    std::uint32_t channelCount = 0;
    std::atomic<bool> wrongBlock{false};
};

} // namespace haylen::audio
