#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <string>

#include "HarborPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::particles3d {

// A plugin of C hangs a cloth and pours a liquid in a world of its own.
class ContractHarbor3DTest : public ::testing::Test {
  protected:
    // The length of the flag and how far its lower corner lies under the top of the pole before it hangs.
    static constexpr float kLength = 1.2F;
    static constexpr float kHeight = 0.8F;

    [[nodiscard]] const TestHarborTable& getHarbor() const {
        return *static_cast<const TestHarborTable*>(object.table);
    }

    [[nodiscard]] HaylenVec3 blow(HaylenVec3 wind, std::uint32_t updates) {
        HaylenVec3 corner{};
        EXPECT_EQ(getHarbor().blow(object.self, wind, updates, &error), HAYLEN_RESULT_OK) << refusal;
        EXPECT_EQ(getHarbor().findCorner(object.self, &corner, &error), HAYLEN_RESULT_OK) << refusal;
        return corner;
    }

    static void keep(void* user, HaylenString message, HaylenString) {
        static_cast<ContractHarbor3DTest*>(user)->refusal.assign(message.data, message.size);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-harbor", .entry = &haylen_plugin_c_harbor}}}};
    HaylenObject object = app.engine().findObject(core::Names::intern(TEST_HARBOR_SERVICE));
    std::string refusal;
    HaylenError error{.user = this, .write = &keep};
};

TEST_F(ContractHarbor3DTest, TheCornerOfAFlagFollowsTheWind) {
    const HaylenVec3 rest = blow({}, 0);
    EXPECT_FLOAT_EQ(rest.x, kLength);
    EXPECT_FLOAT_EQ(rest.y, -kHeight);

    // The corner sinks in still air, and a wind across the flag carries it away along the wind without stretching the flag.
    const HaylenVec3 hanging = blow({}, 120);
    EXPECT_LT(hanging.y, -kHeight - 0.02F);
    EXPECT_NEAR(hanging.z, 0.0F, 0.01F);
    const HaylenVec3 blown = blow({0.0F, 0.0F, 12.0F}, 180);
    EXPECT_GT(blown.z, kLength * 0.5F);
    EXPECT_LT(std::hypot(blown.x, blown.z), kLength * 1.1F);

    getHarbor().retire(object.self);
    EXPECT_EQ(getHarbor().blow(object.self, {}, 1, &error), HAYLEN_RESULT_STALE);
}

TEST_F(ContractHarbor3DTest, TheWaterOfABoxSettlesAroundABall) {
    constexpr float kRadius = 0.15F;
    float highest = 0.0F;
    float nearest = 0.0F;
    ASSERT_EQ(getHarbor().pour(object.self, {0.7F, kRadius, 0.5F}, kRadius, &error), HAYLEN_RESULT_OK) << refusal;
    ASSERT_EQ(getHarbor().settle(object.self, 0, &highest, &nearest, &error), HAYLEN_RESULT_OK) << refusal;
    EXPECT_NEAR(highest, 0.95F, 1.0e-4F);

    // Half of the box fills all of it to about half of its height.
    ASSERT_EQ(getHarbor().settle(object.self, 240, &highest, &nearest, &error), HAYLEN_RESULT_OK) << refusal;
    EXPECT_GT(highest, 0.3F);
    EXPECT_LT(highest, 0.6F);
    EXPECT_GT(nearest, kRadius);
}

} // namespace haylen::particles3d
