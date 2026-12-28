#include "haylen/input/Gamepads.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/input/GamepadAxis.hpp"
#include "platform/ContractGamepads.hpp"

namespace haylen::input {

std::uint64_t Gamepads::add(Virtual gamepad, core::Lifetime owner) {
    const std::uint64_t id = next;
    entries.emplace(id, Entry{.gamepad = std::move(gamepad), .owner = std::move(owner), .written = {}});
    ++next;

    const std::scoped_lock lock(mutex);
    written.emplace(id, Written{});
    return id;
}

void Gamepads::remove(std::uint64_t id) {
    static_cast<void>(require(id));
    entries.erase(id);

    const std::scoped_lock lock(mutex);
    written.erase(id);
}

// The threads of writers write here, so the state waits under the lock until the next update brings it into the gamepads of the app.
bool Gamepads::write(std::uint64_t id, const State& state) {
    requireState(state);

    const std::scoped_lock lock(mutex);
    const auto found = written.find(id);
    if (found == written.end()) {
        return false;
    }

    Written& gamepad = found->second;
    for (std::size_t button = 0; button < state.buttons.size(); ++button) {
        if (state.buttons[button] && !gamepad.state.buttons[button]) {
            ++gamepad.presses[button];
        }
    }

    gamepad.state = state;
    return true;
}

bool Gamepads::contains(std::uint64_t id) const noexcept {
    return find(id) != nullptr;
}

std::optional<std::size_t> Gamepads::findGamepad(std::uint64_t id) const {
    static_cast<void>(require(id));
    for (std::size_t index = 0; index < holders.size(); ++index) {
        if (holders[index].entry == id) {
            return index;
        }
    }

    return std::nullopt;
}

void Gamepads::rumble(std::size_t index, float low, float high, float seconds) {
    if (index >= Input::kMaxGamepads) {
        throw std::invalid_argument(std::format("A rumble needs a gamepad from 1 to {}.", Input::kMaxGamepads));
    }

    if (!(low >= 0.0F && low <= 1.0F) || !(high >= 0.0F && high <= 1.0F)) {
        throw std::invalid_argument("The motors of a rumble run from 0 to 1.");
    }

    if (!std::isfinite(seconds) || seconds <= 0.0F) {
        throw std::invalid_argument("A rumble lasts a positive number of seconds.");
    }

    rumbling.set(index);
    rumbleHolder(index, low, high, seconds);
}

void Gamepads::stopRumbles() noexcept {
    const std::bitset<Input::kMaxGamepads> stopping = std::exchange(rumbling, {});
    for (std::size_t index = 0; index < stopping.size(); ++index) {
        if (!stopping.test(index)) {
            continue;
        }

        try {
            rumbleHolder(index, 0.0F, 0.0F, 0.0F);
        } catch (...) {
            failures.add(std::current_exception());
        }
    }
}

std::vector<std::exception_ptr> Gamepads::takeFailures() noexcept {
    return failures.take();
}

void Gamepads::clear() {
    entries.clear();
    holders = {};
    rumbling.reset();

    const std::scoped_lock lock(mutex);
    written.clear();
}

// The gamepads of the platform find their places before the virtual ones, so an app without virtual gamepads reads every gamepad of the platform in its slot.
void Gamepads::update(std::span<GamepadState, Input::kMaxGamepads> states) {
    platform::ContractGamepads::read(platform.poll(), platformStates);
    dropEnded();

    std::bitset<Input::kMaxGamepads> freed;
    releaseGone(freed);
    for (std::size_t slot = 0; slot < platformStates.size(); ++slot) {
        const Holder holder{.platformSlot = slot, .entry = 0};
        if (platformStates[slot].connected && !isHeld(holder)) {
            place(holder, slot, freed);
        }
    }

    for (const auto& [id, entry] : entries) {
        const Holder holder{.platformSlot = std::nullopt, .entry = id};
        if (!isHeld(holder)) {
            place(holder, std::nullopt, freed);
        }
    }

    {
        const std::scoped_lock lock(mutex);
        for (const auto& [id, gamepad] : written) {
            entries.at(id).written = gamepad;
        }
    }

    for (std::size_t index = 0; index < states.size(); ++index) {
        const Holder& holder = holders[index];
        GamepadState& target = states[index];
        if (holder.platformSlot) {
            target = platformStates[*holder.platformSlot];
            continue;
        }

        const Entry* entry = find(holder.entry);
        if (entry == nullptr) {
            target = GamepadState{};
            continue;
        }

        target.connected = true;
        target.name = entry->gamepad.name;
        target.labels = entry->gamepad.labels;
        target.buttons = entry->written.state.buttons;
        target.presses = entry->written.presses;
        target.axes = entry->written.state.axes;
        target.motionSensors.reset();
        target.motion = {};
        target.touchpad = {};
    }
}

// The sticks of a gamepad run from -1 to 1 and its triggers from 0 to 1, as the gamepads of every platform report them.
void Gamepads::requireState(const State& state) {
    for (std::size_t index = 0; index < state.axes.size(); ++index) {
        const float value = state.axes[index];
        const bool trigger = index >= static_cast<std::size_t>(GamepadAxis::LeftTrigger);
        const float lowest = trigger ? 0.0F : -1.0F;
        if (!(value >= lowest && value <= 1.0F)) {
            const std::string_view name = core::EnumNames<GamepadAxis>::name(static_cast<GamepadAxis>(index));
            throw std::invalid_argument(std::format("The axis \"{}\" of a virtual gamepad runs from {} to 1.", name, lowest));
        }
    }
}

const Gamepads::Entry* Gamepads::find(std::uint64_t id) const noexcept {
    const auto found = entries.find(id);
    if (found == entries.end() || found->second.owner.isEnded()) {
        return nullptr;
    }

    return &found->second;
}

const Gamepads::Entry& Gamepads::require(std::uint64_t id) const {
    const Entry* entry = find(id);
    if (entry == nullptr) {
        throw std::out_of_range(std::format("The virtual gamepad {} was removed or its owner ended.", id));
    }

    return *entry;
}

bool Gamepads::isHeld(const Holder& holder) const noexcept {
    for (const Holder& held : holders) {
        if (held.platformSlot == holder.platformSlot && held.entry == holder.entry) {
            return true;
        }
    }

    return false;
}

// A gamepad takes the place it prefers when it is free, or the first free place, and waits for a place while every place is held. A place that another gamepad left in this update stays empty until the next one.
void Gamepads::place(const Holder& holder, std::optional<std::size_t> preferred, const std::bitset<Input::kMaxGamepads>& freed) noexcept {
    if (preferred && holders[*preferred].isFree() && !freed.test(*preferred)) {
        holders[*preferred] = holder;
        return;
    }

    for (std::size_t index = 0; index < holders.size(); ++index) {
        if (holders[index].isFree() && !freed.test(index)) {
            holders[index] = holder;
            return;
        }
    }
}

void Gamepads::releaseGone(std::bitset<Input::kMaxGamepads>& freed) noexcept {
    for (std::size_t index = 0; index < holders.size(); ++index) {
        const Holder& holder = holders[index];
        const bool platformGone = holder.platformSlot && !platformStates[*holder.platformSlot].connected;
        const bool virtualGone = holder.entry != 0 && find(holder.entry) == nullptr;
        if (platformGone || virtualGone) {
            holders[index] = {};
            freed.set(index);
        }
    }
}

// The rumble of a virtual gamepad runs a copy of its function, which may remove the gamepad while it runs.
void Gamepads::rumbleHolder(std::size_t index, float low, float high, float seconds) {
    const Holder& holder = holders[index];
    if (holder.platformSlot) {
        platform.rumble(static_cast<std::uint32_t>(*holder.platformSlot), low, high, seconds);
        return;
    }

    const Entry* entry = find(holder.entry);
    if (entry != nullptr && entry->gamepad.rumble) {
        const std::function<void(float, float, float)> run = entry->gamepad.rumble;
        run(low, high, seconds);
    }
}

// The virtual gamepads whose owner ended leave as the removed ones do.
void Gamepads::dropEnded() {
    std::erase_if(entries, [](const auto& entry) { return entry.second.owner.isEnded(); });

    const std::scoped_lock lock(mutex);
    std::erase_if(written, [this](const auto& state) { return !entries.contains(state.first); });
}

} // namespace haylen::input
