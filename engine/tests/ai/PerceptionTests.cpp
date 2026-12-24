#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/ai/Perception.hpp"
#include "haylen/ai/PerceptionClock.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::ai {

// Reports stimuli into perceptions and checks their memory: targets perceived once while sight sees them, lost when it stops, forgotten after their time, sounds perceived each time, a full memory, the strongest record and updates that allocate nothing.
class PerceptionTest : public ::testing::Test {
  protected:
    [[nodiscard]] static Perception::Stimulus seen(std::uint64_t target, math::Vec3 position = {}) {
        return {.target = target, .sense = Sense::Sight, .team = 2, .position = position, .strength = 1.0F};
    }

    [[nodiscard]] static Perception::Stimulus heard(std::uint64_t target, float strength, math::Vec3 position = {}) {
        return {.target = target, .sense = Sense::Hearing, .team = 4, .position = position, .strength = strength};
    }

    [[nodiscard]] static std::vector<PerceptionChange> changesOf(const Perception& perception) {
        std::vector<PerceptionChange> changes;
        for (const Perception::Event& event : perception.getEvents()) {
            changes.push_back(event.change);
        }

        return changes;
    }

    [[nodiscard]] static std::string errorOf(const auto& call) {
        try {
            call();
        } catch (const std::exception& exception) {
            return exception.what();
        }

        return {};
    }
};

TEST_F(PerceptionTest, PerceivesATargetOnceWhileSightSeesItAndLosesItWhereItWasLastSeen) {
    Perception perception;
    perception.report(seen(7, {1.0F, 0.0F, 0.0F}));
    perception.update(0.1F);
    EXPECT_EQ(changesOf(perception), std::vector<PerceptionChange>{PerceptionChange::Perceived});
    ASSERT_NE(perception.find(7), nullptr);
    EXPECT_TRUE(perception.find(7)->sensed);
    EXPECT_EQ(perception.find(7)->team, 2U);

    perception.report(seen(7, {2.0F, 0.0F, 0.0F}));
    perception.update(0.1F);
    EXPECT_TRUE(perception.getEvents().empty());
    EXPECT_EQ(perception.find(7)->position.x, 2.0F);

    perception.update(0.1F);
    EXPECT_EQ(changesOf(perception), std::vector<PerceptionChange>{PerceptionChange::Lost});
    EXPECT_FALSE(perception.find(7)->sensed);
    EXPECT_EQ(perception.find(7)->position.x, 2.0F);

    perception.report(seen(7, {3.0F, 0.0F, 0.0F}));
    perception.update(0.1F);
    EXPECT_EQ(changesOf(perception), std::vector<PerceptionChange>{PerceptionChange::Perceived});
}

TEST_F(PerceptionTest, ForgetsATargetOnceItGoesUnsensedForItsTime) {
    Perception perception({.forgetAfter = 1.0F, .maxRecords = 8});
    perception.report(seen(3));
    perception.update(0.5F);
    perception.update(0.4F);
    EXPECT_EQ(changesOf(perception), std::vector<PerceptionChange>{PerceptionChange::Lost});

    // The second since sight last saw the target runs out between these updates.
    perception.update(0.05F);
    EXPECT_TRUE(perception.getEvents().empty());
    perception.update(0.1F);
    EXPECT_EQ(changesOf(perception), std::vector<PerceptionChange>{PerceptionChange::Forgotten});
    ASSERT_EQ(perception.getEvents().size(), 1U);
    EXPECT_EQ(perception.getEvents()[0].record.target, 3U);
    EXPECT_EQ(perception.find(3), nullptr);
    EXPECT_NEAR(perception.getTime(), 1.05F, 1.0e-5F);
}

TEST_F(PerceptionTest, PerceivesEverySoundAndKeepsSightOfATargetItHears) {
    Perception perception;
    perception.report(heard(5, 0.4F));
    perception.update(0.1F);
    perception.report(heard(5, 0.6F));
    perception.update(0.1F);
    EXPECT_EQ(changesOf(perception), std::vector<PerceptionChange>{PerceptionChange::Perceived});
    EXPECT_EQ(perception.find(5)->sense, Sense::Hearing);
    EXPECT_FALSE(perception.find(5)->sensed);
    EXPECT_EQ(perception.find(5)->strength, 0.6F);

    // A target that sight sees and that makes a sound stays sensed while sight goes on seeing it.
    perception.report(seen(5));
    perception.update(0.1F);
    perception.report(seen(5));
    perception.report(heard(5, 0.2F));
    perception.update(0.1F);
    EXPECT_EQ(changesOf(perception), std::vector<PerceptionChange>{PerceptionChange::Perceived});
    EXPECT_TRUE(perception.find(5)->sensed);
}

// A body and a target of the app under one number are two targets.
TEST_F(PerceptionTest, KeepsBodiesApartFromTheNumbersOfTheApp) {
    Perception perception;
    perception.report({.target = 6, .body = true, .sense = Sense::Touch, .position = {}});
    perception.report({.target = 6, .sense = Sense::Hearing, .position = {}});
    ASSERT_NE(perception.findBody(6), nullptr);
    EXPECT_EQ(perception.findBody(6)->sense, Sense::Touch);
    EXPECT_TRUE(perception.forgetBody(6));
    EXPECT_EQ(perception.findBody(6), nullptr);
    ASSERT_NE(perception.find(6), nullptr);
    EXPECT_EQ(perception.find(6)->sense, Sense::Hearing);
}

TEST_F(PerceptionTest, ForgetsTheTargetSensedLongestAgoToMakeRoom) {
    Perception perception({.forgetAfter = 100.0F, .maxRecords = 2});
    perception.report(heard(1, 1.0F));
    perception.update(1.0F);
    perception.report(heard(2, 1.0F));
    perception.update(1.0F);
    perception.report(heard(3, 1.0F));
    perception.update(1.0F);

    EXPECT_EQ(changesOf(perception), (std::vector<PerceptionChange>{PerceptionChange::Forgotten, PerceptionChange::Perceived}));
    EXPECT_EQ(perception.find(1), nullptr);
    EXPECT_EQ(perception.getRecords().size(), 2U);

    EXPECT_TRUE(perception.forget(2));
    EXPECT_FALSE(perception.forget(2));
    perception.update(0.0F);
    EXPECT_EQ(changesOf(perception), std::vector<PerceptionChange>{PerceptionChange::Forgotten});
}

TEST_F(PerceptionTest, FindsTheStrongestStimulusWithWhatSightSeesFirst) {
    Perception perception;
    perception.report(heard(1, 0.9F));
    perception.report(heard(2, 0.3F));
    perception.update(0.1F);
    ASSERT_NE(perception.findStrongest(), nullptr);
    EXPECT_EQ(perception.findStrongest()->target, 1U);

    perception.report({.target = 9, .sense = Sense::Sight, .team = 1, .position = {}, .strength = 0.5F});
    perception.update(0.1F);
    EXPECT_EQ(perception.findStrongest()->target, 9U);
    EXPECT_EQ(perception.findStrongest(Sense::Hearing)->target, 1U);
    EXPECT_EQ(perception.findStrongest(Sense::Touch), nullptr);
}

TEST_F(PerceptionTest, UpdatesWithoutAllocatingOnceItsStorageGrew) {
    Perception perception;
    // clang-format off
    const auto look = [&perception] {
        for (std::uint64_t target = 0; target < 20; ++target) {
            perception.report(seen(target));
        }
        perception.update(1.0F / 60.0F);
    };
    // clang-format on
    look();
    look();

    const test::AllocationTracker tracker;
    look();
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(perception.getRecords().size(), 20U);
}

// A guard that stands in a scene for months still knows to the frame how long ago it heard something.
TEST_F(PerceptionTest, KnowsHowOldAMemoryIsAfterMonths) {
    Perception perception;
    perception.update(8'388'608.0F);
    perception.report(heard(5, 1.0F));
    perception.update(0.25F);
    const Perception::Record* memory = perception.find(5);
    ASSERT_NE(memory, nullptr);
    EXPECT_EQ(perception.getTime() - memory->time, 0.25);
}

TEST_F(PerceptionTest, RefusesOptionsAndStimuliOutOfTheirRange) {
    EXPECT_EQ(errorOf([] { Perception perception({.forgetAfter = -1.0F, .maxRecords = 8}); }), "The option \"forgetAfter\" of a perception must be a finite number of seconds of at least 0.");
    EXPECT_EQ(errorOf([] { Perception perception({.forgetAfter = 1.0F, .maxRecords = 0}); }), "The option \"maxRecords\" of a perception must be a whole number from 1 to 4096.");

    Perception perception;
    EXPECT_EQ(errorOf([&] { perception.report(heard(1, 1.5F)); }), "The strength of a stimulus of a perception must be a number from 0 to 1.");
    EXPECT_EQ(errorOf([&] { perception.update(-1.0F); }), "A perception updates by a finite time of at least 0 seconds.");
}

// The senses of two worlds may share one perception, whose time one of their clocks runs alone.
TEST_F(PerceptionTest, RunsOnOneClockAtATimeWhichLosesItsTargetsAsItEnds) {
    const auto perception = std::make_shared<Perception>();
    PerceptionClock first;
    PerceptionClock second;
    first.follow(perception);
    second.follow(perception);
    perception->report(seen(7));
    first.advance(0.5F);
    second.advance(0.5F);
    EXPECT_EQ(perception->getTime(), 0.5);
    EXPECT_TRUE(perception->find(7)->sensed);

    first.end();
    EXPECT_EQ(changesOf(*perception), std::vector<PerceptionChange>{PerceptionChange::Lost});
    second.advance(0.5F);
    EXPECT_EQ(perception->getTime(), 1.0);
}

} // namespace haylen::ai
