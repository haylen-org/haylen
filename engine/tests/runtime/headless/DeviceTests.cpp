#include <gtest/gtest.h>

#include <cstdint>
#include <memory>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/FrameDriverClient.hpp"
#include "haylen/platform/FrameDriverProvider.hpp"
#include "runtime/headless/Device.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform::headless {

class HeadlessDeviceTest : public ::testing::Test {
  protected:
    // A plugin of the process that wraps `haylen.platform.FrameDriver` with a pacing of its own, as a runtime of XR does: it starts a frame at every second offer and advances each frame by an eighth of a second, whatever the offers measured.
    class FixedPacing final : public core::Plugin, public FrameDriverProvider {
      public:
        static constexpr double kSeconds = 0.125;

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.fixed-pacing");
            definition.setScope(core::PluginDefinition::Scope::Process);
            definition.wrap(FrameDriverClient::kName, FrameDriverProvider::getObject(), wrapped);
        }

        void setFrameRate(std::int32_t framesPerSecond) noexcept override {
            FrameDriverClient(wrapped).setFrameRate(framesPerSecond);
        }

        [[nodiscard]] FrameDriverClient::Start offer(double, double) noexcept override {
            ++offers;
            return {.plays = offers % 2 == 0, .seconds = kSeconds};
        }

        [[nodiscard]] double getWaitSeconds(double time) noexcept override {
            return FrameDriverClient(wrapped).getWaitSeconds(time);
        }

      private:
        HaylenObject wrapped{};
        int offers = 0;
    };
};

// Every refresh of the display of the device reaches the frame driver as the plugins of the process wrap it, which decides which refreshes play and by how much each frame advances the app.
TEST_F(HeadlessDeviceTest, PlaysTheFramesThatTheFrameDriverOfTheProcessStarts) {
    // clang-format off
    test::EngineFixture fixture({}, nullptr, {.processPlugins = [](core::PluginSet& set) {
        set.add(std::make_unique<FixedPacing>());
    }});
    // clang-format on

    int played = 0;
    for (int refresh = 0; refresh < 4; ++refresh) {
        played += fixture.device().refresh() ? 1 : 0;
    }

    EXPECT_EQ(played, 2);
    EXPECT_DOUBLE_EQ(fixture.engine().getClock().getUnscaledDelta(), FixedPacing::kSeconds);
}

} // namespace haylen::platform::headless
