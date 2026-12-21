#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <string>

#include "haylen/ai/InfluenceMapsClient.hpp"
#include "haylen/ai/PerceptionChange.hpp"
#include "haylen/ai/PerceptionsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::ai {

// Plugins of every language keep influence maps and the perceptions of their agents by their handles through `haylen.ai.InfluenceMaps` and `haylen.ai.Perceptions`.
class AiServicesTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        maps = fixture.engine().getClient<InfluenceMapsClient>();
        perceptions = fixture.engine().getClient<PerceptionsClient>();
        lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    }

    // The changes that an update writes, each with its target, such as "perceived 7".
    [[nodiscard]] std::string changesAfter(HaylenHandle perception, float seconds) const {
        std::string changes;
        perceptions.update(perception, seconds, HaylenSink{.write = &AiServicesTest::collectEvent, .user = &changes});
        return changes;
    }

    // The targets that a perception remembers, each marked with "*" while it is sensed.
    [[nodiscard]] std::string recordsOf(HaylenHandle perception) const {
        std::string records;
        perceptions.getRecords(perception, HaylenSink{.write = &AiServicesTest::collectRecord, .user = &records});
        return records;
    }

    // The result that a call fails with, or `HAYLEN_RESULT_OK` for a call that worked.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    static void collectEvent(void* user, const void* item) {
        const PerceptionsClient::Event event = PerceptionsClient::Event::fromC(*static_cast<const HaylenAiPerceptionsEvent*>(item));
        auto& changes = *static_cast<std::string*>(user);
        changes += (changes.empty() ? "" : ",") + std::string(core::EnumNames<PerceptionChange>::name(event.change)) + " " + std::to_string(event.record.target);
    }

    static void collectRecord(void* user, const void* item) {
        const PerceptionsClient::Record record = PerceptionsClient::Record::fromC(*static_cast<const HaylenAiPerceptionsRecord*>(item));
        auto& records = *static_cast<std::string*>(user);
        records += (records.empty() ? "" : ",") + std::to_string(record.target) + (record.sensed ? "*" : "");
    }

    test::EngineFixture fixture;
    InfluenceMapsClient maps;
    PerceptionsClient perceptions;
    core::LifetimesClient lifetimes;
};

TEST_F(AiServicesTest, AnInfluenceMapStampsSpreadsAndFindsItsSpots) {
    const HaylenHandle map = maps.create(0, {.columns = 8, .rows = 8, .cellSize = 2.0F, .origin = {}, .next = nullptr});
    maps.stamp(map, {5.0F, 5.0F}, 1.0F, 1.0F, Falloff::Constant);
    EXPECT_FLOAT_EQ(maps.getCell(map, 2, 2), 1.0F);
    EXPECT_FLOAT_EQ(maps.sample(map, {5.0F, 5.0F}), 1.0F);

    maps.propagate(map, 0.5F, 0.0F);
    EXPECT_GT(maps.getCell(map, 3, 2), 0.0F);
    EXPECT_LT(maps.getCell(map, 3, 2), 1.0F);

    maps.setCell(map, 6, 6, 4.0F);
    const InfluenceMapsClient::Spot highest = maps.findHighest(map, {8.0F, 8.0F}, 100.0F);
    ASSERT_TRUE(highest.found);
    EXPECT_FLOAT_EQ(highest.value, 4.0F);
    EXPECT_FLOAT_EQ(highest.position.x, 13.0F);
    maps.fill(map, -1.0F);
    maps.scale(map, 2.0F);
    EXPECT_FLOAT_EQ(maps.findLowest(map, {8.0F, 8.0F}, 2.0F).value, -2.0F);
    EXPECT_FALSE(maps.findHighest(map, {-100.0F, -100.0F}, 1.0F).found);

    EXPECT_EQ(resultOf([&] { (void)maps.getCell(map, 8, 0); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { (void)maps.create(0, {.columns = 0, .rows = 4, .cellSize = 1.0F, .origin = {}, .next = nullptr}); }), HAYLEN_RESULT_INVALID);
    maps.release(map);
    EXPECT_EQ(resultOf([&] { (void)maps.sample(map, {}); }), HAYLEN_RESULT_STALE);
}

TEST_F(AiServicesTest, APerceptionPerceivesLosesAndForgetsItsTargets) {
    const HaylenHandle perception = perceptions.create(0, {.forgetAfter = 1.0F, .maxRecords = 8, .next = nullptr});
    perceptions.report(perception, {.target = 7, .sense = Sense::Sight, .team = 2, .position = {1.0F, 0.0F, 0.0F}, .strength = 1.0F, .next = nullptr});
    perceptions.report(perception, {.target = 9, .sense = Sense::Hearing, .team = 4, .position = {}, .strength = 0.5F, .next = nullptr});
    EXPECT_EQ(changesAfter(perception, 0.1F), "perceived 7,perceived 9");
    EXPECT_EQ(recordsOf(perception), "7*,9");

    EXPECT_EQ(changesAfter(perception, 0.1F), "lost 7");
    EXPECT_TRUE(perceptions.forget(perception, 9));
    EXPECT_FALSE(perceptions.forget(perception, 9));
    EXPECT_EQ(changesAfter(perception, 1.0F), "forgotten 9,forgotten 7");
    EXPECT_EQ(recordsOf(perception), "");

    EXPECT_EQ(resultOf([&] { perceptions.report(perception, {.target = 1, .sense = Sense::Touch, .team = 0, .position = {}, .strength = 2.0F, .next = nullptr}); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { (void)changesAfter(perception, -1.0F); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { (void)perceptions.create(0, {.forgetAfter = 1.0F, .maxRecords = 0, .next = nullptr}); }), HAYLEN_RESULT_INVALID);
}

TEST_F(AiServicesTest, MapsAndPerceptionsEndWithTheirOwner) {
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle map = maps.create(owner, {.columns = 2, .rows = 2, .cellSize = 1.0F, .origin = {}, .next = nullptr});
    const HaylenHandle perception = perceptions.create(owner, {.forgetAfter = 1.0F, .maxRecords = 4, .next = nullptr});
    lifetimes.end(owner);

    EXPECT_EQ(resultOf([&] { maps.fill(map, 1.0F); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { (void)recordsOf(perception); }), HAYLEN_RESULT_STALE);
}

} // namespace haylen::ai
