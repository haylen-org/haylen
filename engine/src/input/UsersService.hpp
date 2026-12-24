#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/Users.hpp"
#include "haylen/input/UsersProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {
class ActionMaps;
class Input;
} // namespace haylen::input

namespace haylen::input {

// The provider of `haylen.input.Users`, which adds and pairs the users of the action maps of the input of the player for plugins, each with an action map of its own that reads its pairing.
class UsersService final : public input::UsersProvider {
  public:
    UsersService(input::ActionMaps& maps, const input::Input& state) noexcept : actions(maps), input(state) {}

    // Takes the engine, whose lifetimes turn the owners of the contract into the owners of the users, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] std::uint32_t add(const input::UsersClient::Pairing& pairing, HaylenOwner owner) override;
    void pair(std::uint32_t user, const input::UsersClient::Pairing& pairing) override;
    void remove(std::uint32_t user) noexcept override;
    [[nodiscard]] std::uint32_t getGamepadUser(std::uint32_t gamepad) noexcept override;
    [[nodiscard]] bool isLost(std::uint32_t user) override;

    [[nodiscard]] static input::Users::Pairing toPairing(const input::UsersClient::Pairing& pairing);

  private:
    input::ActionMaps& actions;
    const input::Input& input;
    core::Engine* engine = nullptr;
};

} // namespace haylen::input
