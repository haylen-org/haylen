#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "audio/SoundGraphState.hpp"
#include "audio/Waveshaper.hpp"
#include "haylen/audio/Delay.hpp"
#include "haylen/audio/FilterEffect.hpp"
#include "haylen/audio/SoundGraph.hpp"

namespace haylen::audio {

// One node of a sound graph as one stream plays it, with what it keeps between two blocks. The nodes that only change channels hand their input on, since the connections convert the channels.
class SoundGraphNode final {
  public:
    // The longest time that a delay takes in seconds, which bounds the memory of a node.
    static constexpr float kLongestDelay = 10.0F;

    SoundGraphNode(const SoundGraph::Node& value, std::uint32_t streamRate, std::uint32_t channelCount);

    // Turns the input of a block into its output in place.
    void process(const SoundGraphState::Parameters& parameters, std::span<float> samples);

    // The seconds that the node sounds after its input fell silent.
    [[nodiscard]] double getTail() const noexcept;

  private:
    // The seconds that the filters and the oversampling ring for.
    static constexpr double kRing = 0.05;
    static constexpr float kLowestCutoff = 0.1F;
    static constexpr float kLowestQuality = 0.0001F;

    [[nodiscard]] static std::optional<FilterEffect::Kind> findFilter(SoundGraph::Kind kind) noexcept;
    void filterBlock(const SoundGraphState::Parameters& parameters, std::span<float> samples);
    void delayBlock(const SoundGraphState::Parameters& parameters, std::span<float> samples);
    void scaleBlock(float target, std::span<float> samples);
    void oscillate(const SoundGraphState::Parameters& parameters, std::span<float> samples);
    [[nodiscard]] float getWave(double step) const noexcept;

    // The correction that rounds the jump of a wave over the samples beside it, which keeps the harmonics above half the rate out.
    [[nodiscard]] static float smoothJump(double place, double step) noexcept;

    SoundGraph::Node node;
    std::uint32_t rate;
    std::uint32_t channels;
    std::unique_ptr<FilterEffect> filter;
    std::unique_ptr<Delay> delay;
    std::optional<Waveshaper> shaper;
    std::vector<float> input;
    double phase = 0.0;

    // The gain that sounds, the one that it moves to and what it changes by in each frame until it is there.
    std::optional<float> gain{};
    float gainTarget = 0.0F;
    float gainStep = 0.0F;
};

} // namespace haylen::audio
