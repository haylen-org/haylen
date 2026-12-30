#pragma once

#include <miniaudio.h>

#include <cstdint>

#include "audio/EffectNode.hpp"
#include "audio/TapSet.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/Mixer.hpp"

namespace haylen::audio {

// The end of a bus while taps hear it, between the last effect of the bus and the bus above it, which hands the taps of the bus every block and leaves the sound as it is. The mixer places it as the first tap of the bus opens and takes it out once the last one closed.
class BusTap final : public Effect {
  public:
    BusTap(ma_node_graph& graph, TapSet& set, Mixer::BusId bus, std::uint32_t count);

    [[nodiscard]] ma_node* getNode() noexcept {
        return graphNode.get();
    }

    // Feeds what the bus plays into another node, the bus above it or the end of the mix.
    void setDestination(ma_node* value) noexcept;

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    void prepare(std::uint32_t sampleRate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    TapSet& taps;
    Mixer::BusId source;
    std::uint32_t channels;
    EffectNode graphNode;
};

} // namespace haylen::audio
