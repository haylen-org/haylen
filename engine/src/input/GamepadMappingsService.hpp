#pragma once

#include <cstdint>
#include <map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/input/GamepadMappingsClient.hpp"
#include "haylen/input/GamepadMappingsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {
class GamepadMappings;
}

namespace haylen::input {

// The provider of `haylen.input.GamepadMappings`, which adds the mappings of plugins to the mappings of the input of the player, until they are removed or their owners end.
class GamepadMappingsService final : public input::GamepadMappingsProvider {
  public:
    explicit GamepadMappingsService(input::GamepadMappings& target) noexcept : mappings(target) {}

    // Takes the engine, whose lifetimes turn the owners of the contract into the owners of the mappings, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] std::uint32_t add(const input::GamepadMappingsClient::Mapping& mapping, HaylenOwner owner) override;
    void remove(std::uint32_t mapping) noexcept override;

  private:
    input::GamepadMappings& mappings;
    core::Engine* engine = nullptr;
    std::map<std::uint32_t, core::Connection> added;
    std::uint32_t next = 1;
};

} // namespace haylen::input
