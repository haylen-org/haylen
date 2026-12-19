#include "plugins/UsersService.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Input.hpp"

namespace haylen::plugins {

// A pairing that another user holds fails as invalid, with the sentence that names the device and its user.
std::uint32_t UsersService::add(const input::UsersClient::Pairing& pairing, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    try {
        return actions.getUsers().add(actions.create(toDevices(pairing)), input, lifetime).id;
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void UsersService::pair(std::uint32_t user, const input::UsersClient::Pairing& pairing) {
    if (actions.getUsers().findUser(user) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The user {} was removed or its owner ended.", user));
    }

    try {
        actions.getUsers().pair(user, toDevices(pairing), input);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void UsersService::remove(std::uint32_t user) noexcept {
    actions.getUsers().remove(user);
}

std::uint32_t UsersService::getGamepadUser(std::uint32_t gamepad) noexcept {
    if (gamepad == 0) {
        return 0;
    }

    const input::Users::User* found = actions.getUsers().findGamepadUser(gamepad - 1);
    return found != nullptr ? found->id : 0;
}

bool UsersService::isLost(std::uint32_t user) {
    const input::Users::User* found = actions.getUsers().findUser(user);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The user {} was removed or its owner ended.", user));
    }

    return found->lost;
}

// A pairing names one gamepad from 1 or none with 0, so a user never reads every gamepad.
input::ActionMap::Devices UsersService::toDevices(const input::UsersClient::Pairing& pairing) {
    using Gamepads = input::ActionMap::Devices::Gamepads;
    const bool gamepad = pairing.gamepad != 0;
    return input::ActionMap::Devices{
        .keyboard = pairing.keyboard,
        .mouse = pairing.mouse,
        .gamepads = gamepad ? Gamepads::One : Gamepads::None,
        .gamepad = gamepad ? pairing.gamepad - 1 : 0,
        .virtualControls = pairing.virtualControls,
        .virtualPrefix = std::string(pairing.virtualPrefix),
    };
}

} // namespace haylen::plugins
