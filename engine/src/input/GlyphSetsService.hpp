#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/input/GlyphSetClient.hpp"
#include "haylen/input/GlyphSetsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {

class Input;

// The provider of `haylen.input.GlyphSets`, which adds the sets of glyphs of plugins to the sets of the input of the player, until they are removed or their owners end, and finds the glyphs of the prompts of plugins in all of them.
class GlyphSetsService final : public input::GlyphSetsProvider {
  public:
    explicit GlyphSetsService(Input& player) noexcept : input(player) {}

    // Takes the engine, whose lifetimes turn the owners of the contract into the owners of the sets, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(input::GlyphSetClient set, HaylenOwner owner) override;
    void remove(HaylenHandle set) override;
    [[nodiscard]] std::string_view findGlyph(std::string_view binding, std::uint32_t gamepad) override;

  private:
    Input& input;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;

    // The path that the last call of `findGlyph` found, which the caller reads until its next call.
    std::string glyph;
};

} // namespace haylen::input
