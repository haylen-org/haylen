#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::core {

class SnapshotsTest : public ::testing::Test {
  protected:
    // A part whose state is one number, which keeps the number of each step it saved and counts its calls.
    class Counter final : public SnapshotPartProvider {
      public:
        std::uint64_t save(std::uint64_t step) override {
            saved[step] = value;
            ++saves;
            return static_cast<std::uint64_t>(value) * 31U;
        }

        void restore(std::uint64_t step) override {
            const auto found = saved.find(step);
            if (found == saved.end()) {
                throw ContractError(HAYLEN_RESULT_NOT_FOUND, "The counter keeps nothing of the step.");
            }

            value = found->second;
        }

        void discard(std::uint64_t before) noexcept override {
            std::erase_if(saved, [before](const auto& entry) { return entry.first < before; });
            discardedBefore = before;
        }

        int value = 0;
        int saves = 0;
        std::optional<std::uint64_t> discardedBefore;
        std::map<std::uint64_t, int> saved;
    };

    void SetUp() override {
        types.add<Snapshots::ResimulationChanged>();
    }

    [[nodiscard]] static HaylenResult failureOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    TypeRegistry types;
    FrameQueue queue;
    EventBus events{types, queue};
    Snapshots snapshots{events};
    Counter health;
    Counter score;
};

TEST_F(SnapshotsTest, SavesAndRestoresEveryPartByStep) {
    snapshots.add("score", score.getClient());
    snapshots.add("health", health.getClient());
    health.value = 10;
    score.value = 1;
    const std::uint64_t first = snapshots.save(0);

    health.value = 4;
    score.value = 7;
    const std::uint64_t second = snapshots.save(1);
    EXPECT_NE(first, second);

    snapshots.restore(0);
    EXPECT_EQ(health.value, 10);
    EXPECT_EQ(score.value, 1);
    EXPECT_EQ(snapshots.getHash(0), first);
    EXPECT_EQ(snapshots.save(0), first);

    // The hashes follow the order of the names, which every machine shares whatever order the parts were added in.
    const std::span<const Snapshots::PartHash> hashes = snapshots.getHashes(1);
    ASSERT_EQ(hashes.size(), 2U);
    EXPECT_EQ(hashes[0].name, "health");
    EXPECT_EQ(hashes[0].hash, 4U * 31U);
    EXPECT_EQ(hashes[1].name, "score");
}

TEST_F(SnapshotsTest, ReportsThePartsThatDifferBetweenMachines) {
    snapshots.add("health", health.getClient());
    snapshots.add("score", score.getClient());
    health.value = 3;
    score.value = 5;
    snapshots.save(8);

    const std::vector<Snapshots::PartHash> same{{.name = "health", .hash = 3U * 31U}, {.name = "score", .hash = 5U * 31U}};
    EXPECT_FALSE(snapshots.compare(8, same));

    const std::vector<Snapshots::PartHash> other{{.name = "score", .hash = 6U * 31U}, {.name = "ammo", .hash = 2}};
    const std::optional<Snapshots::Desync> desync = snapshots.compare(8, other);
    ASSERT_TRUE(desync);
    EXPECT_EQ(desync->step, 8U);
    ASSERT_EQ(desync->parts.size(), 3U);
    EXPECT_EQ(desync->parts[0].name, "health");
    EXPECT_EQ(desync->parts[0].local, 3U * 31U);
    EXPECT_FALSE(desync->parts[0].remote);
    EXPECT_EQ(desync->parts[1].name, "score");
    EXPECT_EQ(desync->parts[1].remote, 6U * 31U);
    EXPECT_EQ(desync->parts[2].name, "ammo");
    EXPECT_FALSE(desync->parts[2].local);
}

TEST_F(SnapshotsTest, RefusesStepsItForgotAndPartsAddedAfterAStep) {
    EXPECT_EQ(failureOf([this] { snapshots.add("", health.getClient()); }), HAYLEN_RESULT_INVALID);
    snapshots.add("health", health.getClient());
    EXPECT_EQ(failureOf([this] { snapshots.add("health", score.getClient()); }), HAYLEN_RESULT_INVALID);
    snapshots.save(0);
    snapshots.save(1);

    snapshots.discard(1);
    EXPECT_FALSE(snapshots.hasStep(0));
    EXPECT_TRUE(snapshots.hasStep(1));
    EXPECT_EQ(health.discardedBefore, 1U);
    EXPECT_EQ(failureOf([this] { snapshots.restore(0); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(failureOf([this] { static_cast<void>(snapshots.getHash(0)); }), HAYLEN_RESULT_NOT_FOUND);

    // A part that holds no state of a step would stay in the future, so the restore fails before it moves any part.
    health.value = 9;
    snapshots.add("score", score.getClient());
    EXPECT_EQ(failureOf([this] { snapshots.restore(1); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(health.value, 9);
}

TEST_F(SnapshotsTest, LetsGoOfThePartsThatWereRemovedOrWhoseOwnerEnded) {
    LifetimeSource owner;
    snapshots.add("health", health.getClient(), owner.getLifetime());
    Connection link = snapshots.add("score", score.getClient());
    EXPECT_EQ(snapshots.size(), 2U);

    owner.end();
    link.disconnect();
    snapshots.save(0);
    EXPECT_EQ(snapshots.size(), 0U);
    EXPECT_EQ(health.saves, 0);
    EXPECT_TRUE(snapshots.getHashes(0).empty());
}

TEST_F(SnapshotsTest, PublishesWhenTheStepsStartAndStopPlayingAgain) {
    std::vector<bool> changes;
    events.on<Snapshots::ResimulationChanged>([&changes](const Snapshots::ResimulationChanged& changed, EventBus::Event&) { changes.push_back(changed.resimulating); });

    snapshots.setResimulating(true);
    snapshots.setResimulating(true);
    EXPECT_TRUE(snapshots.isResimulating());
    snapshots.setResimulating(false);
    EXPECT_EQ(changes, (std::vector<bool>{true, false}));
}

} // namespace haylen::core
