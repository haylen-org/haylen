#pragma once

#include <map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/input/GlyphSetClient.hpp"
#include "haylen/input/GlyphSetsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {
class GlyphSets;
}

namespace haylen::plugins {

// The provider of `haylen.input.GlyphSets`, which adds the sets of glyphs of plugins to the sets of the input of the player, until they are removed or their owners end.
class GlyphSetsService final : public input::GlyphSetsProvider {
  public:
    explicit GlyphSetsService(input::GlyphSets& target) noexcept : sets(target) {}

    // Takes the engine, whose lifetimes turn the owners of the contract into the owners of the sets, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(input::GlyphSetClient set, HaylenOwner owner) override;
    void remove(HaylenHandle set) override;

  private:
    input::GlyphSets& sets;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::plugins
