#pragma once

#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/Passes3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Materials3DService;
class Renderer3D;

// The provider of `haylen.graphics3d.Passes3D`, which adds the passes of plugins, drawn with the materials of `Materials3DService`, to the 3D renderer under their names until they are removed or their owners end.
class Passes3DService final : public Passes3DProvider {
  public:
    Passes3DService(Renderer3D& target, const Materials3DService& source) noexcept : renderer(target), materials(source) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every entry once the plugin stops, before its renderer stops.
    void stop() {
        passes.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, const Passes3DClient::Options& options, HaylenOwner owner) override;
    void remove(HaylenHandle pass) override;

  private:
    Renderer3D& renderer;
    const Materials3DService& materials;
    core::Engine* engine = nullptr;
    core::OwnedEntries<core::Connection> passes{[](core::Connection connection) { connection.disconnect(); }};
};

} // namespace haylen::graphics3d
