#pragma once

#include <span>
#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/ConsoleCommandClient.hpp"
#include "haylen/debug/ConsoleCommandsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

class DebugPlugin;

// The provider of `haylen.debug.ConsoleCommands`, which adds the commands of plugins to the developer console of the debug plugin. A command leaves once it is removed, replaced or its owner ends.
class ConsoleCommandsService final : public ConsoleCommandsProvider {
  public:
    explicit ConsoleCommandsService(DebugPlugin& target) noexcept : plugin(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, std::string_view help, std::span<const HaylenString> parameters, ConsoleCommandClient command, HaylenOwner owner) override;
    void remove(HaylenHandle command) override;

  private:
    DebugPlugin& plugin;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::debug
