#include <gtest/gtest.h>

#include <cstdint>
#include <numbers>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/EdgeInsets.hpp"
#include "haylen/platform/SafeAreaClient.hpp"
#include "haylen/platform/SafeAreaSimulation.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

class SafeAreaTest : public ::testing::Test {
  protected:
    template <typename Client> [[nodiscard]] static Client find(const core::Engine& engine) {
        return Client(engine.findObject(core::Names::intern(Client::kName)));
    }

    // Records every `SafeAreaChanged` that a plugin hears through the contract while the owner lives.
    struct Listener {
        std::vector<SafeAreaClient::SafeAreaChanged> heard;

        void listen(const core::Engine& engine, HaylenOwner owner) {
            const std::uint32_t type = find<core::TypesClient>(engine).find(SafeAreaClient::SafeAreaChanged::kName);
            // clang-format off
            find<core::EventsClient>(engine).listen(type, core::ContractCallback::make<core::EventsClient::Delivery>([this](const core::EventsClient::Delivery& delivery) {
                heard.push_back(SafeAreaClient::SafeAreaChanged::fromC(*static_cast<const HaylenPlatformSafeAreaSafeAreaChanged*>(delivery.event.pointer)));
            }), {.owner = owner, .priority = 0, .channel = "", .next = nullptr});
            // clang-format on
        }
    };

    test::EngineFixture fixture;
};

TEST_F(SafeAreaTest, HandsTheSafeAreaOfTheWindowThroughTheContract) {
    fixture.device().setSafeAreaInsets({.left = 10.0F, .top = 40.0F, .right = 10.0F, .bottom = 20.0F});

    const EdgeInsets insets = find<SafeAreaClient>(fixture.engine()).getInsets();

    EXPECT_EQ(insets.left, 10.0F);
    EXPECT_EQ(insets.top, 40.0F);
    EXPECT_EQ(insets.right, 10.0F);
    EXPECT_EQ(insets.bottom, 20.0F);
}

// The safe area of a round screen keeps to the largest square inside its circle, and an edge that the system keeps wider stays wider, whether the device or the simulation of a round watch is round.
TEST_F(SafeAreaTest, KeepsTheSafeAreaOfARoundScreenInsideItsCircle) {
    fixture.device().resize({400.0F, 400.0F});
    fixture.device().setSafeAreaInsets({.left = 0.0F, .top = 80.0F, .right = 0.0F, .bottom = 0.0F});
    fixture.device().setRound(true);
    fixture.frames(1);

    const float corner = (400.0F - (400.0F / std::numbers::sqrt2_v<float>)) * 0.5F;
    const EdgeInsets insets = find<SafeAreaClient>(fixture.engine()).getInsets();
    EXPECT_TRUE(fixture.engine().isScreenRound());
    EXPECT_FLOAT_EQ(insets.left, corner);
    EXPECT_EQ(insets.top, 80.0F);
    EXPECT_FLOAT_EQ(insets.right, corner);
    EXPECT_FLOAT_EQ(insets.bottom, corner);

    fixture.engine().setSafeAreaSimulation(SafeAreaSimulation::fromJson("television"));
    EXPECT_FALSE(fixture.engine().isScreenRound());

    fixture.device().setRound(false);
    fixture.engine().setSafeAreaSimulation(SafeAreaSimulation::fromJson("watchRound"));
    EXPECT_TRUE(fixture.engine().isScreenRound());
    EXPECT_FLOAT_EQ(find<SafeAreaClient>(fixture.engine()).getInsets().top, corner);
}

// A frame publishes the safe area once for each change, whether the device or its simulation moved it, and a frame without a change publishes nothing.
TEST_F(SafeAreaTest, PublishesEveryChangeOnce) {
    const core::LifetimesClient lifetimes = find<core::LifetimesClient>(fixture.engine());
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    Listener listener;
    listener.listen(fixture.engine(), owner);

    fixture.frames(2);
    EXPECT_TRUE(listener.heard.empty());

    fixture.device().setSafeAreaInsets({.left = 0.0F, .top = 60.0F, .right = 0.0F, .bottom = 30.0F});
    fixture.frames(2);
    ASSERT_EQ(listener.heard.size(), 1U);
    EXPECT_EQ(listener.heard.back().top, 60.0F);
    EXPECT_EQ(listener.heard.back().bottom, 30.0F);

    fixture.engine().setSafeAreaSimulation(SafeAreaSimulation::fromJson("television"));
    fixture.frames(2);
    EXPECT_EQ(listener.heard.size(), 2U);

    lifetimes.end(owner);
}

} // namespace haylen::platform
