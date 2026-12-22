#pragma once

#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/Antialiasing3DClient.hpp"
#include "haylen/3d/graphics/Antialiasings3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Renderer3D;

// The provider of `haylen.graphics3d.Antialiasings3D`, which adds the antialiasing methods of plugins to the 3D renderer under their names until they are removed or their owners end.
class Antialiasings3DService final : public Antialiasings3DProvider {
  public:
    explicit Antialiasings3DService(Renderer3D& target) noexcept : renderer(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every method once the plugin stops, before its renderer stops.
    void stop() {
        methods.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, Antialiasing3DClient method, HaylenOwner owner) override;
    void remove(HaylenHandle method) override;

  private:
    Renderer3D& renderer;
    core::Engine* engine = nullptr;
    core::OwnedEntries<core::Connection> methods{[](core::Connection connection) { connection.disconnect(); }};
};

} // namespace haylen::graphics3d
