#pragma once

#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/BehaviorOperations3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::nodes3d {
class BehaviorOperations3D;
}

namespace haylen::graphics3d {

// The provider of `haylen.graphics3d.BehaviorOperations3D`, which adds the operations of plugins to those that the behavior graphs of the models find, until they are removed or their owners end.
class BehaviorOperations3DService final : public BehaviorOperations3DProvider {
  public:
    explicit BehaviorOperations3DService(nodes3d::BehaviorOperations3D& target) noexcept : operations(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every operation once the plugin stops.
    void stop() {
        added.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view extension, std::string_view name, BehaviorOperation3DClient operation, HaylenOwner owner) override;
    void remove(HaylenHandle operation) override;

  private:
    // An operation among those of the graphs, with the lifetime that tells the nodes that run it once it left.
    struct Entry {
        core::Connection connection{};
        std::shared_ptr<core::LifetimeSource> presence{};
    };

    static void leave(const Entry& entry);

    nodes3d::BehaviorOperations3D& operations;
    core::Engine* engine = nullptr;
    core::OwnedEntries<Entry> added{&BehaviorOperations3DService::leave};
};

} // namespace haylen::graphics3d
