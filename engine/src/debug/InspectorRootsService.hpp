#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/InspectorRootClient.hpp"
#include "haylen/debug/InspectorRootsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

class DebugPlugin;

// The provider of `haylen.debug.InspectorRoots`, which adds the roots of plugins to the inspector of the debug plugin by name. A root leaves once it is removed or its owner ends.
class InspectorRootsService final : public InspectorRootsProvider {
  public:
    explicit InspectorRootsService(DebugPlugin& target) noexcept : plugin(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, InspectorRootClient root, HaylenOwner owner) override;
    void remove(HaylenHandle root) override;

  private:
    DebugPlugin& plugin;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::debug
