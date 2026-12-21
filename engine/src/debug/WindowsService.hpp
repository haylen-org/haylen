#pragma once

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/WindowClient.hpp"
#include "haylen/debug/WindowsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

class DebugPlugin;

// The provider of `haylen.debug.Windows`, which adds the windows of plugins to the windows of the debug tools. A window leaves once it is removed or its owner ends.
class WindowsService final : public WindowsProvider {
  public:
    explicit WindowsService(DebugPlugin& target) noexcept : plugin(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(WindowClient window, HaylenOwner owner) override;
    void remove(HaylenHandle window) override;

  private:
    DebugPlugin& plugin;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::debug
