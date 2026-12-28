#include "runtime/worker/Gamepads.hpp"

#include <algorithm>

#include "haylen/input/GamepadAxis.hpp"
#include "runtime/GamepadVendors.hpp"

namespace haylen::platform::worker {

void Gamepads::update(std::span<const Record> records) {
    current.clear();
    connected.clear();

    for (const Record& record : records) {
        if (record.index >= kMaxIndices) {
            continue;
        }

        current.push_back(record);
        connected.push_back(&identities[record.index]);
    }

    slots.update(connected);
}

void Gamepads::poll(std::span<input::GamepadState> states) const {
    for (std::size_t slot = 0; slot < states.size(); ++slot) {
        const std::optional<std::size_t> index = getIndex(slot);
        const auto found = index ? std::ranges::find(current, *index, &Record::index) : current.end();
        if (found == current.end()) {
            states[slot] = {};
            continue;
        }

        read(*found, states[slot]);
    }
}

std::optional<std::size_t> Gamepads::getIndex(std::size_t slot) const noexcept {
    const void* controller = slots.getController(slot);
    if (controller == nullptr) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(static_cast<const std::uint8_t*>(controller) - identities.data());
}

void Gamepads::read(const Record& record, input::GamepadState& state) {
    const std::optional<std::uint16_t> vendor = GamepadVendors::findInBrowserId(record.id);
    state.connected = true;
    state.name.assign(record.id);
    state.labels = vendor ? GamepadVendors::getLabels(*vendor) : input::GamepadLabels::Unknown;
    state.vendor = vendor.value_or(0);
    state.product = GamepadVendors::findProductInBrowserId(record.id).value_or(0);

    for (const auto& [place, button] : kButtons) {
        state.buttons[static_cast<std::size_t>(button)] = record.buttons[place] >= kDownPoint;
        state.presses[static_cast<std::size_t>(button)] = record.presses[place];
    }

    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)] = std::clamp(record.axes[0], -1.0F, 1.0F);
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftY)] = std::clamp(record.axes[1], -1.0F, 1.0F);
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightX)] = std::clamp(record.axes[2], -1.0F, 1.0F);
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightY)] = std::clamp(record.axes[3], -1.0F, 1.0F);
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftTrigger)] = std::clamp(record.buttons[kLeftTrigger], 0.0F, 1.0F);
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightTrigger)] = std::clamp(record.buttons[kRightTrigger], 0.0F, 1.0F);
}

} // namespace haylen::platform::worker
