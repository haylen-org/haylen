#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace haylen::net {

// The commands of the players of a match by the number of their steps, which a network model keeps to play the steps again after a command arrives late. A command is the bytes that the game encodes for one player in one step, such as the buttons that are down. A step whose command has not arrived yet takes a prediction, the newest command of the player before it, and a command that arrives later and differs from the prediction marks its step as the mismatch from which the model plays again. The history keeps a bounded window of steps in memory that it reserves once, so it allocates nothing while a match runs.
class CommandHistory final {
  public:
    static constexpr std::size_t kMaxPlayers = 64;
    static constexpr std::size_t kMaxSteps = 1024;
    static constexpr std::size_t kMaxCommandSize = 4096;

    struct Options {
        std::size_t players = 2;

        // The steps that the history keeps at once, from the first step that a player has not confirmed, which bounds how far a model predicts ahead of the slowest player.
        std::size_t steps = 128;

        // The largest command in bytes.
        std::size_t commandSize = 64;
    };

    // The command of a player in a step, which stays valid until the next call that changes the history.
    struct Command {
        std::span<const std::byte> bytes;

        // Whether the player sent it, rather than a prediction.
        bool confirmed = false;
    };

    CommandHistory();
    explicit CommandHistory(const Options& options);

    // Keeps the command that a player sent for a step, the index of the player counting from 0. A step whose prediction differs from the command becomes the mismatch that `takeMismatch` returns, while a command that a player sends twice for a step must be the same. Throws `std::invalid_argument` for a player or a command that the options do not take, a second command that differs and a step that the history no longer keeps.
    void add(std::size_t player, std::uint64_t step, std::span<const std::byte> command);

    // Returns the command of a player in a step: the one the player sent, or a prediction, the newest command of the player before the step or no bytes before the first one, which the history keeps to compare with the command that arrives. Throws `std::invalid_argument` for a step that the history no longer keeps or that lies beyond its window.
    [[nodiscard]] Command get(std::size_t player, std::uint64_t step);

    // Returns the earliest step whose prediction a command contradicted since the last call, from which the model restores its snapshot and plays again, or nothing.
    [[nodiscard]] std::optional<std::uint64_t> takeMismatch() noexcept;

    // The first step that some player has not confirmed yet, so every step before it is final and its snapshots can be discarded.
    [[nodiscard]] std::uint64_t getUnconfirmedStep() const noexcept {
        return unconfirmed;
    }

    // The first step that the history keeps.
    [[nodiscard]] std::uint64_t getFirstStep() const noexcept {
        return first;
    }

    [[nodiscard]] std::size_t getPlayers() const noexcept {
        return settings.players;
    }

  private:
    enum class State : std::uint8_t { Empty, Predicted, Confirmed };

    struct Slot {
        std::uint64_t step = 0;
        std::uint32_t size = 0;
        State state = State::Empty;
    };

    static void validate(const Options& options);
    void checkPlayer(std::size_t player) const;

    // Moves the window so it holds the step, which it does only as far as the first step that some player has not confirmed.
    void reach(std::uint64_t step);
    void advanceUnconfirmed() noexcept;

    [[nodiscard]] Slot& getSlot(std::size_t player, std::uint64_t step) noexcept;
    [[nodiscard]] std::span<std::byte> getBytes(std::size_t player, std::uint64_t step) noexcept;
    [[nodiscard]] bool isConfirmed(std::size_t player, std::uint64_t step) noexcept;

    // Writes the prediction of a player for a step into its slot.
    void predict(std::size_t player, std::uint64_t step);

    Options settings;
    std::vector<Slot> slots;
    std::vector<std::byte> commands;

    // The command of each player in the step before the window, which predicts the first steps of the window.
    std::vector<std::byte> previous;
    std::vector<std::uint32_t> previousSizes;

    std::uint64_t first = 0;
    std::uint64_t unconfirmed = 0;
    std::optional<std::uint64_t> mismatch;
};

} // namespace haylen::net
