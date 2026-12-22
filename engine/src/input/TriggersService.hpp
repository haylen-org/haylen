#pragma once

#include <cstdint>
#include <map>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/input/TriggerClient.hpp"
#include "haylen/input/TriggersProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {
class Triggers;
}

namespace haylen::input {

// The provider of `haylen.input.Triggers`, which adds the triggers of plugins to the triggers of the input of the player, until they are removed or their owners end.
class TriggersService final : public input::TriggersProvider {
  public:
    explicit TriggersService(input::Triggers& target) noexcept : triggers(target) {}

    // Takes the engine, whose lifetimes turn the owners of the contract into the owners of the triggers, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, input::TriggerClient trigger, HaylenOwner owner) override;
    void remove(HaylenHandle trigger) override;

  private:
    input::Triggers& triggers;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, std::uint64_t> added;
    HaylenHandle next = 1;
};

} // namespace haylen::input
