#include "haylen/net/CommandHistory.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

namespace haylen::net {

CommandHistory::CommandHistory() : CommandHistory(Options{}) {}

CommandHistory::CommandHistory(const Options& options) : settings(options) {
    validate(options);
    slots.resize(options.players * options.steps);
    commands.resize(options.players * options.steps * options.commandSize);
    previous.resize(options.players * options.commandSize);
    previousSizes.resize(options.players);
}

void CommandHistory::validate(const Options& options) {
    if (options.players == 0 || options.players > kMaxPlayers) {
        throw std::invalid_argument(std::format("A command history takes from 1 to {} players, and {} is not.", kMaxPlayers, options.players));
    }

    if (options.steps == 0 || options.steps > kMaxSteps) {
        throw std::invalid_argument(std::format("A command history keeps from 1 to {} steps, and {} is not.", kMaxSteps, options.steps));
    }

    if (options.commandSize == 0 || options.commandSize > kMaxCommandSize) {
        throw std::invalid_argument(std::format("A command of a command history holds from 1 to {} bytes at most, and {} is not.", kMaxCommandSize, options.commandSize));
    }
}

void CommandHistory::checkPlayer(std::size_t player) const {
    if (player >= settings.players) {
        throw std::invalid_argument(std::format("The command history has {} players, so it has no player {}.", settings.players, player + 1));
    }
}

CommandHistory::Slot& CommandHistory::getSlot(std::size_t player, std::uint64_t step) noexcept {
    return slots[(static_cast<std::size_t>(step % settings.steps) * settings.players) + player];
}

std::span<std::byte> CommandHistory::getBytes(std::size_t player, std::uint64_t step) noexcept {
    const std::size_t index = (static_cast<std::size_t>(step % settings.steps) * settings.players) + player;
    return std::span<std::byte>(commands).subspan(index * settings.commandSize, settings.commandSize);
}

bool CommandHistory::isConfirmed(std::size_t player, std::uint64_t step) noexcept {
    const Slot& slot = getSlot(player, step);
    return slot.step == step && slot.state == State::Confirmed;
}

void CommandHistory::reach(std::uint64_t step) {
    if (step < first) {
        throw std::invalid_argument(std::format("The command history no longer keeps the step {}, since its first step is {}. Keep more steps.", step, first));
    }

    if (step < first + settings.steps) {
        return;
    }

    const std::uint64_t start = step - settings.steps + 1;
    if (mismatch && start > *mismatch) {
        throw std::invalid_argument(std::format("The command history keeps {} steps, so it cannot reach the step {} before the model plays the step {} again, whose prediction was wrong. Play the mismatch again before more commands arrive, or keep more steps.", settings.steps, step, *mismatch));
    }

    if (start > unconfirmed) {
        throw std::invalid_argument(std::format("The command history keeps {} steps, so it cannot reach the step {} while a player has not confirmed the step {}. Keep more steps, or wait for the commands of the slowest player.", settings.steps, step, unconfirmed));
    }

    // Every step that leaves the window is confirmed, and the last one of each player predicts the steps after it.
    for (std::size_t player = 0; player < settings.players; ++player) {
        const std::span<const std::byte> last = getBytes(player, start - 1);
        const std::uint32_t size = getSlot(player, start - 1).size;
        std::ranges::copy(last.first(size), previous.begin() + static_cast<std::ptrdiff_t>(player * settings.commandSize));
        previousSizes[player] = size;
    }

    for (std::uint64_t leaving = first; leaving < start; ++leaving) {
        for (std::size_t player = 0; player < settings.players; ++player) {
            getSlot(player, leaving).state = State::Empty;
        }
    }

    first = start;
}

void CommandHistory::advanceUnconfirmed() noexcept {
    while (unconfirmed < first + settings.steps) {
        for (std::size_t player = 0; player < settings.players; ++player) {
            if (!isConfirmed(player, unconfirmed)) {
                return;
            }
        }

        ++unconfirmed;
    }
}

void CommandHistory::add(std::size_t player, std::uint64_t step, std::span<const std::byte> command) {
    checkPlayer(player);
    if (command.size() > settings.commandSize) {
        throw std::invalid_argument(std::format("The command of player {} holds {} bytes, and the command history takes at most {}.", player + 1, command.size(), settings.commandSize));
    }

    reach(step);
    Slot& slot = getSlot(player, step);
    const std::span<std::byte> bytes = getBytes(player, step);
    const bool same = slot.step == step && slot.size == command.size() && std::ranges::equal(bytes.first(slot.size), command);
    if (slot.step == step && slot.state == State::Confirmed) {
        if (!same) {
            throw std::invalid_argument(std::format("The player {} sent two different commands for the step {}.", player + 1, step));
        }

        return;
    }

    if (slot.step == step && slot.state == State::Predicted && !same) {
        mismatch = std::min(mismatch.value_or(step), step);
    }

    std::ranges::copy(command, bytes.begin());
    slot = {.step = step, .size = static_cast<std::uint32_t>(command.size()), .state = State::Confirmed};
    advanceUnconfirmed();
}

void CommandHistory::predict(std::size_t player, std::uint64_t step) {
    const std::span<std::byte> target = getBytes(player, step);
    std::span<const std::byte> source(previous.data() + (player * settings.commandSize), previousSizes[player]);
    for (std::uint64_t earlier = step; earlier > first; --earlier) {
        if (isConfirmed(player, earlier - 1)) {
            source = getBytes(player, earlier - 1).first(getSlot(player, earlier - 1).size);
            break;
        }
    }

    std::ranges::copy(source, target.begin());
    getSlot(player, step) = {.step = step, .size = static_cast<std::uint32_t>(source.size()), .state = State::Predicted};
}

CommandHistory::Command CommandHistory::get(std::size_t player, std::uint64_t step) {
    checkPlayer(player);
    reach(step);
    if (!isConfirmed(player, step)) {
        predict(player, step);
    }

    const Slot& slot = getSlot(player, step);
    return {.bytes = getBytes(player, step).first(slot.size), .confirmed = slot.state == State::Confirmed};
}

std::optional<std::uint64_t> CommandHistory::takeMismatch() noexcept {
    const std::optional<std::uint64_t> taken = mismatch;
    mismatch.reset();
    return taken;
}

} // namespace haylen::net
