#include <gtest/gtest.h>

#include <memory>
#include <set>
#include <vector>

#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/debug/DrawingsClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/plugins/Graphics2DPlugin.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::debug {

// Plugins of every language reach the debug tools through the services of the contract.
class DebugServicesTest : public ::testing::Test {
  protected:
    // The drawer of a plugin, which keeps the kinds of the canvases it drew into.
    class Recorder final : public DrawerProvider {
      public:
        void draw(DebugDrawClient target) override {
            destinations.push_back(target.getDestination());
            target.drawLine({0.0F, 0.0F, 0.0F}, {4.0F, 4.0F, 0.0F}, target.getUnitSize(), math::Color::white());
        }

        std::vector<DrawingDestination> destinations;
    };

    // Draws a circle in a world canvas and another in a screen canvas.
    void drawFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([](core::Engine& engine) {
            graphics2d::Renderer2D& renderer = engine.getService<plugins::Graphics2DPlugin>().getRenderer();
            const graphics2d::Camera camera;
            renderer.beginWorld(camera);
            renderer.drawCircle({10.0F, 10.0F}, 4.0F, math::Color::white());
            renderer.beginScreen();
            renderer.drawCircle({40.0F, 40.0F}, 4.0F, math::Color::white());
        }));
        // clang-format on
        fixture.frames(1);
    }

    test::EngineFixture fixture;
};

// A drawer draws into every canvas while its drawing is on, and leaves with its owner.
TEST_F(DebugServicesTest, DrawsTheDrawerOfAPluginWhileItsDrawingIsOnUntilItsOwnerEnds) {
    fixture.frames(1);
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto drawings = fixture.engine().getClient<DrawingsClient>();
    const HaylenOwner owner = lifetimes.create({});
    Recorder recorder;
    const HaylenHandle drawer = drawings.add("routes", recorder.getClient(), owner);

    drawFrame();
    EXPECT_TRUE(recorder.destinations.empty());

    drawings.enable("routes");
    EXPECT_TRUE(drawings.isEnabled("routes"));
    drawFrame();
    EXPECT_EQ(std::set(recorder.destinations.begin(), recorder.destinations.end()), (std::set{DrawingDestination::World, DrawingDestination::Screen}));

    // The toggle turns every drawing off while any is on, and then every drawing with a drawer, such as the one that the 2D physics adds through the registry.
    drawings.toggle();
    EXPECT_FALSE(drawings.isEnabled("routes"));
    drawings.toggle();
    EXPECT_TRUE(drawings.isEnabled("physics2d"));
    drawings.disable("physics2d");
    EXPECT_FALSE(drawings.isEnabled("physics2d"));

    lifetimes.end(owner);
    recorder.destinations.clear();
    drawFrame();
    EXPECT_TRUE(recorder.destinations.empty());
    EXPECT_THROW(drawings.remove(drawer), core::ContractError);
}

TEST_F(DebugServicesTest, RefusesADrawerWithoutTheNameOfItsDrawing) {
    fixture.frames(1);
    const auto drawings = fixture.engine().getClient<DrawingsClient>();
    Recorder recorder;
    try {
        (void)drawings.add("", recorder.getClient(), 0);
        FAIL() << "A drawer without a name must be refused.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::debug
