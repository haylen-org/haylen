#pragma once

#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/ViewEffect3DClient.hpp"
#include "haylen/3d/graphics/ViewEffects3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class ContractViewEffect3D;
class Renderer3D;

// The provider of `haylen.graphics3d.ViewEffects3D`, which adds the effects of the screen of plugins to the 3D renderer under their names until they are removed or their owners end.
class ViewEffects3DService final : public ViewEffects3DProvider {
  public:
    explicit ViewEffects3DService(Renderer3D& target) noexcept : renderer(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every effect once the plugin stops, before its renderer stops.
    void stop() {
        effects.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, ViewEffect3DClient effect, HaylenOwner owner) override;
    void remove(HaylenHandle effect) override;

  private:
    // An effect that joined the renderer, which its adapter reaches through the object of the plugin.
    struct Entry {
        std::shared_ptr<ContractViewEffect3D> effect;
        core::Connection connection;
    };

    static void leave(const Entry& entry);

    Renderer3D& renderer;
    core::Engine* engine = nullptr;
    core::OwnedEntries<Entry> effects{&ViewEffects3DService::leave};
};

} // namespace haylen::graphics3d
