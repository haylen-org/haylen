#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/ToneMappings3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Renderer3D;

// The provider of `haylen.graphics3d.ToneMappings3D`, which adds the tone mappings of plugins to the 3D renderer under their names until they are removed or their owners end.
class ToneMappings3DService final : public ToneMappings3DProvider {
  public:
    explicit ToneMappings3DService(Renderer3D& target) noexcept : renderer(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every entry once the plugin stops, before its renderer stops.
    void stop() {
        toneMappings.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, std::span<const std::byte> shader, HaylenOwner owner) override;
    void remove(HaylenHandle toneMapping) override;

  private:
    Renderer3D& renderer;
    core::Engine* engine = nullptr;
    core::OwnedEntries<core::Connection> toneMappings{[](core::Connection connection) { connection.disconnect(); }};
};

} // namespace haylen::graphics3d
