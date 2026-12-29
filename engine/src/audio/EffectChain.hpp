#pragma once

#include <miniaudio.h>

#include <memory>
#include <vector>

#include "haylen/audio/Effect.hpp"

namespace haylen::audio {

// The effects between a source node and the node it feeds, such as a voice and its bus or a bus and its parent, in the order they were added. The audio thread follows a change of the wiring from its next block.
class EffectChain final {
  public:
    EffectChain(ma_engine& owner, ma_node* input, ma_node* output) noexcept : engine(owner), source(input), destination(output) {}

    // Releases every effect without connecting the source again, since the chain ends only together with its source.
    ~EffectChain();

    EffectChain(const EffectChain&) = delete;
    EffectChain& operator=(const EffectChain&) = delete;

    // Throws `std::invalid_argument` for an empty effect, an effect that already processes another bus or voice, or an effect of another mixer.
    void add(std::shared_ptr<Effect> effect);

    // Places an effect of the mixer itself after its other effects of this kind and before every effect of the chain, such as the high shelf or the speaker panner of a positional voice, which the list of effects leaves out and which stays until the chain ends.
    void addLeading(std::shared_ptr<Effect> effect);

    // Takes such an effect out of the chain again, whose place its source closes, once the mixing thread is done with it.
    void removeLeading(const Effect& effect);

    // Lets every effect go from the chain and from the node graph of its mixer and returns the effects of the list, so a mixer that builds its graph again adds them to new chains. The source stays unconnected, as when the chain ends.
    [[nodiscard]] std::vector<std::shared_ptr<Effect>> release();

    // Does nothing for an effect that is not in the chain.
    void remove(const Effect& effect);

    // Feeds another node from the end of the chain, such as the bus that a voice moves to or the node of its sends.
    void setDestination(ma_node* value);

    [[nodiscard]] const ma_node* getDestination() const noexcept {
        return destination;
    }

    [[nodiscard]] const std::vector<std::shared_ptr<Effect>>& getEffects() const noexcept {
        return effects;
    }

    // Returns how long the chain keeps sounding after its source falls silent, which adds up along the chain and its leading effects.
    [[nodiscard]] float getTail() const noexcept;

  private:
    [[nodiscard]] static ma_node* nodeOf(const Effect& effect) noexcept;
    [[nodiscard]] ma_node* getHead() const noexcept;
    void prepare(Effect& effect);

    ma_engine& engine;
    ma_node* source;
    ma_node* destination;
    std::vector<std::shared_ptr<Effect>> effects;
    std::vector<std::shared_ptr<Effect>> leading;
};

} // namespace haylen::audio
