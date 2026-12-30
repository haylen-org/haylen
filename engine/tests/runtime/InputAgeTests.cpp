#include <gtest/gtest.h>

#include <memory>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/Event.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

// Measures the time from the moment that the platform hands the player a key until the display of the null device shows the first frame that draws it, on the clock of that display.
class InputAgeTest : public ::testing::Test {
  protected:
    static constexpr double kRefresh = 1.0 / 60.0;

    // Plays presses of a key, one for each frame whose work takes the seconds, and returns the age that each one had on the display.
    [[nodiscard]] std::vector<double> playPresses(double work) {
        bool held = false;
        bool seen = false;
        // clang-format off
        app.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
            seen = engine.getService<input::Input>().isKeyDown(input::Key::Space) == held;
            getDevice().spendTime(work);
            graphics2d::Renderer2D& renderer = engine.getService<graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.drawRect({0.0F, 0.0F, 10.0F, 10.0F}, seen ? math::Color::white() : math::Color::black());
        }));
        // clang-format on
        app.frames(4);
        getDevice().showFrames(kRefresh);
        app.frames(4);

        std::vector<double> ages;
        for (int press = 0; press < 6; ++press) {
            held = !held;
            seen = false;
            const double read = getDevice().getDisplayTime();
            app.handleEvent({.type = held ? Event::Type::KeyDown : Event::Type::KeyUp, .key = input::Key::Space});
            app.frames(1);
            EXPECT_TRUE(seen) << press;
            ages.push_back(getDevice().getShownTime() - read);
            EXPECT_NEAR(getDevice().getInputAge().value_or(0.0), ages.back(), 1e-9) << press;
        }

        return ages;
    }

    [[nodiscard]] gpu::NullDevice& getDevice() noexcept {
        return app.device().getGpu();
    }

    test::EngineFixture app;
};

// The player waits for the display before the platform reads the input and never after it, so what the person does shows at the next refresh, whatever the work of the frame leaves of the refresh.
TEST_F(InputAgeTest, ShowsTheInputOfAFrameAtTheNextRefresh) {
    for (const double work : {0.0, 0.004, 0.015}) {
        for (const double age : playPresses(work)) {
            EXPECT_NEAR(age, kRefresh, 1e-6) << work;
        }
    }
}

// A frame whose work takes longer than a refresh misses one, and its input is no older than the refreshes that the work takes.
TEST_F(InputAgeTest, KeepsTheInputOfASlowFrameAsYoungAsItsWork) {
    for (const double age : playPresses(kRefresh * 1.5)) {
        EXPECT_NEAR(age, kRefresh * 2.0, 1e-6);
    }
}

} // namespace haylen::platform
