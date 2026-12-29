#include <gtest/gtest.h>

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "platform/ContractDisplays.hpp"
#include "platform/SystemDisplaysService.hpp"

namespace haylen::platform {

class SystemDisplaysTest : public ::testing::Test {
  protected:
    // A desktop of two monitors, the second to the right of the primary one, which run in different modes.
    [[nodiscard]] static std::vector<Display> twoMonitors() {
        return {
            {.id = "left", .name = "Studio", .bounds = {0.0F, 0.0F, 2560.0F, 1440.0F}, .workArea = {0.0F, 25.0F, 2560.0F, 1415.0F}, .pixelDensity = 2.0F, .refreshRate = 120.0F, .primary = true, .modes = {{.width = 5120, .height = 2880, .refreshRate = 120.0F, .pixelDensity = 2.0F}, {.width = 2560, .height = 1440, .refreshRate = 60.0F, .pixelDensity = 1.0F}}},
            {.id = "right", .name = "Side", .bounds = {2560.0F, 0.0F, 1920.0F, 1080.0F}, .workArea = {2560.0F, 0.0F, 1920.0F, 1080.0F}, .pixelDensity = 1.0F, .refreshRate = 60.0F, .modes = {{.width = 1920, .height = 1080, .refreshRate = 60.0F, .pixelDensity = 1.0F}}},
        };
    }

    [[nodiscard]] static math::Rect2D windowFrame() {
        return {100.0F, 100.0F, 800.0F, 600.0F};
    }
};

// The modes of every display share one buffer of the provider, so each display must come back with its own modes alone.
TEST_F(SystemDisplaysTest, HandsEveryDisplayWithItsOwnModesThroughTheContract) {
    SystemDisplaysService service(&SystemDisplaysTest::twoMonitors, [] { return std::string("right"); }, &SystemDisplaysTest::windowFrame);
    const SystemDisplaysClient client = service.getClient();

    EXPECT_EQ(ContractDisplays::read(client), twoMonitors());
    EXPECT_EQ(client.getWindowDisplayId(), "right");
    EXPECT_EQ(client.getWindowFrame(), windowFrame());
}

// A computer whose only monitor sleeps lists no display until it wakes, and the app runs on meanwhile.
TEST_F(SystemDisplaysTest, KeepsTheDisplaysThatItKnewWhileTheSystemListsNone) {
    bool asleep = false;
    // clang-format off
    SystemDisplaysService service([&asleep] { return asleep ? std::vector<Display>() : twoMonitors(); }, [&asleep] { return std::string(asleep ? "" : "right"); }, &SystemDisplaysTest::windowFrame);
    // clang-format on
    const SystemDisplaysClient client = service.getClient();
    EXPECT_EQ(ContractDisplays::read(client), twoMonitors());
    EXPECT_EQ(client.getWindowDisplayId(), "right");

    asleep = true;
    EXPECT_EQ(ContractDisplays::read(client), twoMonitors());
    EXPECT_EQ(client.getWindowDisplayId(), "right");
}

TEST_F(SystemDisplaysTest, GrantsEveryScreenAtOnceOnAPlatformThatListsEveryDisplay) {
    SystemDisplaysService service(&SystemDisplaysTest::twoMonitors, [] { return std::string("left"); }, &SystemDisplaysTest::windowFrame);
    const SystemDisplaysClient client = service.getClient();
    std::optional<SystemAnswer> answer;

    client.requestEveryScreen(ContractAnswers::make([&answer](SystemAnswer value) { answer = std::move(value); }));

    EXPECT_FALSE(client.hasUnlistedDisplays());
    ASSERT_TRUE(answer);
    EXPECT_EQ(answer->state, SystemAnswer::State::Granted);
    EXPECT_TRUE(answer->missing.empty());
}

// A refusal crosses the contract with its sentence and everything that the app lacks, which the app shows to the developer.
TEST_F(SystemDisplaysTest, CarriesARefusalWithWhatTheAppLacks) {
    const SystemAnswer refusal{.state = SystemAnswer::State::Unsupported, .missing = {{.kind = "permissionsPolicy", .name = "window-management", .file = "index.html", .snippet = "allow=\"window-management\""}}, .message = "The page may not see every screen."};
    // clang-format off
    SystemDisplaysService service(&SystemDisplaysTest::twoMonitors, [] { return std::string("left"); }, [] { return true; }, [&refusal](const std::function<void(SystemAnswer answer)>& callback) { callback(refusal); }, &SystemDisplaysTest::windowFrame);
    // clang-format on
    const SystemDisplaysClient client = service.getClient();
    std::optional<SystemAnswer> answer;

    client.requestEveryScreen(ContractAnswers::make([&answer](SystemAnswer value) { answer = std::move(value); }));

    EXPECT_TRUE(client.hasUnlistedDisplays());
    ASSERT_TRUE(answer);
    EXPECT_EQ(answer->state, SystemAnswer::State::Unsupported);
    EXPECT_EQ(answer->missing, refusal.missing);
    EXPECT_EQ(answer->message, refusal.message);
}

} // namespace haylen::platform
