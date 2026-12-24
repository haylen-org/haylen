#pragma once

#include <vector>

#include "haylen/contract/c/HaylenText.h"
#include "haylen/text/Effect.hpp"
#include "haylen/text/EffectClient.hpp"

namespace haylen::text {

// An effect of rich text that a plugin adds through `haylen.text.Effects`, which changes the glyphs of each tag in one call.
class ContractEffect final {
  public:
    // Throws `std::invalid_argument` for an effect without its object.
    explicit ContractEffect(EffectClient effect);

    void apply(const Effect::Run& run, const Effect::Parameters& parameters);

  private:
    EffectClient client;

    // The glyphs in the form of the contract, whose storage every tag and frame reuses.
    std::vector<HaylenTextEffectGlyph> storage;
};

} // namespace haylen::text
