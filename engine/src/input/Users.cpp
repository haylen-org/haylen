#include "haylen/input/Users.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/input/Input.hpp"
#include "haylen/input/UsersClient.hpp"

namespace haylen::input {

void Users::start(const core::TypesClient& types, core::EventsClient value) {
    lostType = UsersClient::UserDeviceLost::addType(types);
    regainedType = UsersClient::UserDeviceRegained::addType(types);
    events = value;
}

const Users::User& Users::add(std::shared_ptr<ActionMap> actions, const Pairing& pairing, const Input& input, core::Lifetime owner) {
    checkPairing(0, pairing);
    actions->setDevices(toDevices(pairing));
    const bool lost = isLost(actions->getDevices(), input);
    return users.emplace_back(User{.id = next++, .actions = std::move(actions), .owner = std::move(owner), .lost = lost});
}

void Users::pair(std::uint32_t id, const Pairing& pairing, const Input& input) {
    User& user = require(id);
    checkPairing(id, pairing);
    user.actions->setDevices(toDevices(pairing));
    user.lost = isLost(user.actions->getDevices(), input);
}

void Users::remove(std::uint32_t id) noexcept {
    std::erase_if(users, [id](const User& user) { return user.id == id; });
}

const Users::User* Users::findUser(std::uint32_t id) const noexcept {
    const auto found = std::ranges::find(users, id, &User::id);
    return found != users.end() && !found->owner.isEnded() ? &*found : nullptr;
}

const Users::User* Users::findGamepadUser(std::size_t gamepad) const noexcept {
    // clang-format off
    const auto found = std::ranges::find_if(users, [gamepad](const User& user) {
        const ActionMap::Devices& devices = user.actions->getDevices();
        return !user.owner.isEnded() && devices.gamepads == ActionMap::Devices::Gamepads::One && devices.gamepad == gamepad;
    });
    // clang-format on
    return found != users.end() ? &*found : nullptr;
}

// A user hears of its gamepad once for every change, in the frame that the gamepad left or came back.
void Users::update(const Input& input) {
    std::erase_if(users, [](const User& user) { return user.owner.isEnded(); });

    updated.clear();
    for (const User& user : users) {
        updated.push_back(user.id);
    }

    for (const std::uint32_t id : updated) {
        const auto found = std::ranges::find(users, id, &User::id);
        if (found == users.end()) {
            continue;
        }

        const ActionMap::Devices& devices = found->actions->getDevices();
        const bool lost = isLost(devices, input);
        if (lost == found->lost) {
            continue;
        }

        found->lost = lost;
        const auto gamepad = static_cast<std::uint32_t>(devices.gamepad + 1);
        if (lost) {
            static_cast<void>(UsersClient::UserDeviceLost::emit(events, lostType, {.user = id, .gamepad = gamepad}, ""));
        } else {
            static_cast<void>(UsersClient::UserDeviceRegained::emit(events, regainedType, {.user = id, .gamepad = gamepad}, ""));
        }
    }
}

// A device belongs to one user at a time, so the keyboard, the mouse and each gamepad read the actions of one player alone.
void Users::checkPairing(std::uint32_t id, const Pairing& pairing) const {
    if (pairing.gamepad && *pairing.gamepad >= Input::kMaxGamepads) {
        throw std::invalid_argument(std::format("A user pairs with one of the gamepads from 1 to {}.", Input::kMaxGamepads));
    }

    for (const User& other : users) {
        if (other.id == id || other.owner.isEnded()) {
            continue;
        }

        const ActionMap::Devices& held = other.actions->getDevices();
        if (pairing.keyboard && held.keyboard) {
            throw std::invalid_argument(std::format("The keyboard is paired with user {} already.", other.id));
        }

        if (pairing.mouse && held.mouse) {
            throw std::invalid_argument(std::format("The mouse is paired with user {} already.", other.id));
        }

        if (pairing.virtualControls && held.virtualControls && pairing.virtualPrefix == held.virtualPrefix) {
            throw std::invalid_argument(std::format("The virtual controls with the prefix \"{}\" are paired with user {} already. Give each user a \"virtualPrefix\" of its own.", pairing.virtualPrefix, other.id));
        }

        const bool holdsGamepad = held.gamepads == ActionMap::Devices::Gamepads::One;
        if (pairing.gamepad && holdsGamepad && *pairing.gamepad == held.gamepad) {
            throw std::invalid_argument(std::format("The gamepad {} is paired with user {} already.", *pairing.gamepad + 1, other.id));
        }
    }
}

ActionMap::Devices Users::toDevices(const Pairing& pairing) {
    using Gamepads = ActionMap::Devices::Gamepads;
    return {
        .keyboard = pairing.keyboard,
        .mouse = pairing.mouse,
        .gamepads = pairing.gamepad ? Gamepads::One : Gamepads::None,
        .gamepad = pairing.gamepad.value_or(0),
        .virtualControls = pairing.virtualControls,
        .virtualPrefix = pairing.virtualPrefix,
    };
}

bool Users::isLost(const ActionMap::Devices& devices, const Input& input) noexcept {
    return devices.gamepads == ActionMap::Devices::Gamepads::One && !input.getGamepad(devices.gamepad).connected;
}

Users::User& Users::require(std::uint32_t id) {
    const auto found = std::ranges::find(users, id, &User::id);
    if (found == users.end() || found->owner.isEnded()) {
        throw std::invalid_argument(std::format("The user {} was removed or its owner ended.", id));
    }

    return *found;
}

} // namespace haylen::input
