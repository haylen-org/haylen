#include "input/VirtualGamepadsService.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/input/Controls.hpp"

namespace haylen::input {

HaylenHandle VirtualGamepadsService::add(input::VirtualGamepadClient gamepad, const input::VirtualGamepadsClient::Description& description, HaylenOwner owner) {
    if (!gamepad.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The service \"{}\" adds no gamepad without the object that implements it.", input::VirtualGamepadsClient::kName));
    }

    if (!isKnown(description.labels)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The virtual gamepad \"{}\" has labels that the input does not know.", description.name));
    }

    // clang-format off
    input::Gamepads::Virtual added{
        .name = std::string(description.name),
        .labels = description.labels,
        .rumble = [gamepad](float low, float high, float seconds) { gamepad.rumble(low, high, seconds); },
    };
    // clang-format on
    return gamepads.add(std::move(added), lifetimes->toLifetime(owner));
}

void VirtualGamepadsService::remove(HaylenHandle gamepad) {
    requireAdded(gamepad);
    gamepads.remove(gamepad);
}

void VirtualGamepadsService::write(HaylenHandle gamepad, const input::VirtualGamepadsClient::State& state) {
    const input::Gamepads::State read = readState(gamepad, state);
    bool written = false;
    try {
        written = gamepads.write(gamepad, read);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    if (!written) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The virtual gamepad {} was removed or its owner ended.", gamepad));
    }
}

std::uint32_t VirtualGamepadsService::getGamepad(HaylenHandle gamepad) {
    requireAdded(gamepad);
    const std::optional<std::size_t> index = gamepads.findGamepad(gamepad);
    return index ? static_cast<std::uint32_t>(*index + 1) : 0;
}

// A plugin of another language hands the labels as a number, which names labels only within the names of the labels.
bool VirtualGamepadsService::isKnown(input::GamepadLabels labels) noexcept {
    return core::EnumNames<input::GamepadLabels>::indexOf(labels).has_value();
}

// The buttons and axes past the end of the lists of the plugin are up and at 0.
input::Gamepads::State VirtualGamepadsService::readState(HaylenHandle gamepad, const input::VirtualGamepadsClient::State& state) {
    input::Gamepads::State read;
    if (state.buttons.size() > read.buttons.size() || state.axes.size() > read.axes.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A virtual gamepad has {} buttons and {} axes, so the state of the gamepad {} holds too many.", input::Controls::kGamepadButtonCount, input::Controls::kGamepadAxisCount, gamepad));
    }

    std::ranges::copy(state.buttons, read.buttons.begin());
    std::ranges::copy(state.axes, read.axes.begin());
    return read;
}

void VirtualGamepadsService::requireAdded(HaylenHandle gamepad) const {
    if (!gamepads.contains(gamepad)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The virtual gamepad {} was removed or its owner ended.", gamepad));
    }
}

} // namespace haylen::input
