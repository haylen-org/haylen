#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/net/CommandHistory.hpp"

namespace haylen::net {

class CommandHistoryTest : public ::testing::Test {
  protected:
    // The world of a small game of two players, whose positions each step moves by the commands of the step.
    class World final : public core::SnapshotPartProvider {
      public:
        void step(std::span<const std::byte> first, std::span<const std::byte> second) {
            const std::int64_t moveFirst = first.empty() ? 0 : static_cast<std::int8_t>(first[0]);
            const std::int64_t moveSecond = second.empty() ? 0 : static_cast<std::int8_t>(second[0]);
            positions[0] = (positions[0] * 3) + moveFirst + (positions[1] % 7);
            positions[1] = (positions[1] * 5) + moveSecond - (positions[0] % 11);
            positions[0] %= 1000003;
            positions[1] %= 1000033;
        }

        std::uint64_t save(std::uint64_t step) override {
            saved[step] = positions;
            return (static_cast<std::uint64_t>(positions[0]) * 1000033U) ^ static_cast<std::uint64_t>(positions[1]);
        }

        void restore(std::uint64_t step) override {
            positions = saved.at(step);
        }

        void discard(std::uint64_t before) noexcept override {
            std::erase_if(saved, [before](const auto& entry) { return entry.first < before; });
        }

      private:
        std::array<std::int64_t, 2> positions{1, 2};
        std::map<std::uint64_t, std::array<std::int64_t, 2>> saved;
    };

    // One machine of the match, which runs the steps with the commands it has and plays them again from a snapshot when a command arrives late, as a rollback model does.
    struct Machine {
        core::TypeRegistry types;
        core::FrameQueue queue;
        core::EventBus events{types, queue};
        core::Snapshots snapshots{events};
        CommandHistory history{CommandHistory::Options{.players = 2, .steps = 16, .commandSize = 1}};
        World world;
        std::uint64_t step = 0;
        int rollbacks = 0;

        Machine() {
            types.add<core::Snapshots::ResimulationChanged>();
            snapshots.add("world", world.getClient());
            snapshots.save(0);
        }

        void run(std::uint64_t target) {
            const CommandHistory::Command first = history.get(0, target);
            const CommandHistory::Command second = history.get(1, target);
            world.step(first.bytes, second.bytes);
            snapshots.save(target + 1);
        }

        void advance() {
            if (const std::optional<std::uint64_t> mismatch = history.takeMismatch()) {
                ++rollbacks;
                snapshots.restore(*mismatch);
                snapshots.setResimulating(true);
                for (std::uint64_t again = *mismatch; again < step; ++again) {
                    run(again);
                }

                snapshots.setResimulating(false);
            }

            run(step);
            ++step;
            snapshots.discard(history.getUnconfirmedStep());
        }
    };

    [[nodiscard]] static std::array<std::byte, 1> commandOf(std::size_t player, std::uint64_t step) {
        const std::int64_t move = player == 0 ? static_cast<std::int64_t>(step % 3) - 1 : static_cast<std::int64_t>((step / 5) % 2 == 0 ? 2 : -3);
        return {static_cast<std::byte>(static_cast<std::int8_t>(move))};
    }
};

TEST_F(CommandHistoryTest, PredictsTheNewestCommandAndMarksTheStepThatALateCommandContradicts) {
    CommandHistory history(CommandHistory::Options{.players = 2, .steps = 8, .commandSize = 2});
    const std::array<std::byte, 2> left{std::byte{1}, std::byte{0}};
    const std::array<std::byte, 1> right{std::byte{2}};
    history.add(1, 0, left);

    const CommandHistory::Command sent = history.get(1, 0);
    EXPECT_TRUE(sent.confirmed);
    EXPECT_TRUE(std::ranges::equal(sent.bytes, left));
    EXPECT_TRUE(history.get(0, 0).bytes.empty());

    const CommandHistory::Command predicted = history.get(1, 3);
    EXPECT_FALSE(predicted.confirmed);
    EXPECT_TRUE(std::ranges::equal(predicted.bytes, left));
    static_cast<void>(history.get(1, 2));

    // The command of step 2 matches its prediction, and the command of step 3 does not.
    history.add(1, 2, left);
    EXPECT_FALSE(history.takeMismatch());
    history.add(1, 3, right);
    history.add(1, 3, right);
    EXPECT_EQ(history.takeMismatch(), 3U);
    EXPECT_FALSE(history.takeMismatch());
    EXPECT_TRUE(std::ranges::equal(history.get(1, 5).bytes, right));
    EXPECT_THROW(history.add(1, 3, left), std::invalid_argument);
}

TEST_F(CommandHistoryTest, KeepsAWindowFromTheFirstStepThatAPlayerHasNotConfirmed) {
    CommandHistory history(CommandHistory::Options{.players = 2, .steps = 4, .commandSize = 1});
    const std::array<std::byte, 1> command{std::byte{7}};
    for (std::uint64_t step = 0; step < 3; ++step) {
        history.add(0, step, command);
    }

    history.add(1, 0, command);
    EXPECT_EQ(history.getUnconfirmedStep(), 1U);

    // The window holds the steps 0 to 4 until the second player confirms step 1.
    static_cast<void>(history.get(0, 4));
    EXPECT_EQ(history.getFirstStep(), 1U);
    EXPECT_THROW(static_cast<void>(history.get(0, 5)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(history.get(0, 0)), std::invalid_argument);

    history.add(1, 1, command);
    history.add(1, 2, command);
    EXPECT_EQ(history.getUnconfirmedStep(), 3U);
    EXPECT_TRUE(std::ranges::equal(history.get(1, 6).bytes, command));
    EXPECT_EQ(history.getFirstStep(), 3U);

    EXPECT_THROW(history.add(2, 3, command), std::invalid_argument);
    EXPECT_THROW(history.add(0, 3, std::array<std::byte, 2>{}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(CommandHistory(CommandHistory::Options{.players = 0})), std::invalid_argument);
}

// The steps from a wrong prediction on play again, so they stay in the window even once every player confirmed them.
TEST_F(CommandHistoryTest, KeepsTheStepOfAMismatchUntilTheModelTakesIt) {
    CommandHistory history(CommandHistory::Options{.players = 1, .steps = 4, .commandSize = 1});
    static_cast<void>(history.get(0, 1));
    for (std::uint64_t step = 0; step < 5; ++step) {
        history.add(0, step, std::array{std::byte{7}});
    }

    EXPECT_THROW(history.add(0, 5, std::array{std::byte{7}}), std::invalid_argument);
    EXPECT_EQ(history.takeMismatch(), 1U);
    EXPECT_TRUE(history.get(0, 1).confirmed);
    EXPECT_NO_THROW(history.add(0, 5, std::array{std::byte{7}}));
}

// A machine that hears the second player three steps late plays the steps again from its snapshots and reaches the hash of a machine that heard every command on time.
TEST_F(CommandHistoryTest, RollsBackToTheSameHashWithLateCommands) {
    Machine late;
    Machine onTime;
    constexpr std::uint64_t kSteps = 40;
    constexpr std::uint64_t kDelay = 3;
    for (std::uint64_t step = 0; step < kSteps; ++step) {
        onTime.history.add(0, step, commandOf(0, step));
        onTime.history.add(1, step, commandOf(1, step));
        onTime.advance();

        late.history.add(0, step, commandOf(0, step));
        if (step >= kDelay) {
            late.history.add(1, step - kDelay, commandOf(1, step - kDelay));
        }

        late.advance();
    }

    for (std::uint64_t step = kSteps - kDelay; step < kSteps; ++step) {
        late.history.add(1, step, commandOf(1, step));
    }

    // The last commands contradict the predictions of the last steps, which the machine plays again before its next step.
    late.advance();
    onTime.advance();
    EXPECT_GT(late.rollbacks, 1);
    EXPECT_EQ(onTime.rollbacks, 0);
    EXPECT_EQ(late.snapshots.getHash(kSteps + 1), onTime.snapshots.getHash(kSteps + 1));
    EXPECT_FALSE(late.snapshots.compare(kSteps + 1, onTime.snapshots.getHashes(kSteps + 1)));
    EXPECT_FALSE(late.snapshots.isResimulating());
}

} // namespace haylen::net
