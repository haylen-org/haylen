#pragma once

#include <map>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/debug/DrawerClient.hpp"
#include "haylen/debug/DrawingsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

class DebugPlugin;

// The provider of `haylen.debug.Drawings`, which adds the drawers of plugins to the drawings of the debug plugin by name. A drawer leaves once it is removed or its owner ends.
class DrawingsService final : public DrawingsProvider {
  public:
    explicit DrawingsService(DebugPlugin& target) noexcept : plugin(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, DrawerClient drawer, HaylenOwner owner) override;
    void remove(HaylenHandle drawer) override;
    void enable(std::string_view name) noexcept override;
    void disable(std::string_view name) noexcept override;
    [[nodiscard]] bool isEnabled(std::string_view name) noexcept override;
    void toggle() noexcept override;

  private:
    DebugPlugin& plugin;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::debug
