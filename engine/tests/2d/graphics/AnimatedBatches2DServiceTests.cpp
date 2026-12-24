#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/animation/SpriteAtlases2DClient.hpp"
#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/2d/graphics/AnimatedBatches2DClient.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/animation/StateGraphPlayersClient.hpp"
#include "haylen/animation/StateGraphsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::graphics2d {

// Plugins of every language make crowds, move them through floats and draw them through `haylen.graphics2d.AnimatedBatches2D`.
class AnimatedBatches2DServiceTest : public ::testing::Test {
  protected:
    using Client = AnimatedBatches2DClient;

    // An atlas of four frames of a tenth of a second, which the walk repeats and the fall shows once from the third on.
    void SetUp() override {
        const graphics::Texture sheet = app.engine().getGraphics().createTexture(graphics::Image(64, 16));
        animation2d::SpriteAnimation2D walk{.texture = sheet, .loop = animation::Loop::Loop};
        animation2d::SpriteAnimation2D fall{.texture = sheet, .loop = animation::Loop::Once};
        for (int index = 0; index < 4; ++index) {
            const animation2d::SpriteFrame2D frame{.source = getSource(index), .originalSize = {16.0F, 16.0F}, .duration = 0.1F};
            walk.frames.push_back(frame);
            if (index >= 2) {
                fall.frames.push_back(frame);
            }
        }

        const auto atlas = std::make_shared<animation2d::SpriteAtlas2D>(animation2d::SpriteAtlas2D::assemble(sheet, {}, {{"walk", walk}, {"fall", fall}}));
        const HaylenHandle held = app.engine().getClient<animation2d::SpriteAtlases2DClient>().fromInstance({.type = app.engine().getTypes().get<animation2d::SpriteAtlas2D>().getId(), .pointer = atlas.get()}, 0);
        crowd = batches.create(0, {.atlas = held});
    }

    [[nodiscard]] static math::Rect2D getSource(int frame) {
        return {static_cast<float>(frame) * 16.0F, 0.0F, 16.0F, 16.0F};
    }

    void add(std::uint32_t count) {
        Client::Sprite sprite = batches.getDefaults();
        sprite.animation = "walk";
        static_cast<void>(batches.add(crowd, sprite, count));
    }

    static HaylenResult hear(void* user, const HaylenStruct* arguments, HaylenError*) {
        const auto completed = Client::Completed::fromC(*reinterpret_cast<const HaylenGraphics2DAnimatedBatches2DCompleted*>(arguments));
        static_cast<std::vector<std::uint32_t>*>(user)->assign(completed.sprites.begin(), completed.sprites.end());
        return HAYLEN_RESULT_OK;
    }

    // Returns the sentence of the failure of a call, or an empty text for one that worked.
    template <typename Call> [[nodiscard]] static std::string readFailure(Call&& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.what();
        }

        return {};
    }

    test::EngineFixture app;
    AnimatedBatches2DClient batches = app.engine().getClient<AnimatedBatches2DClient>();
    HaylenHandle crowd = 0;
};

TEST_F(AnimatedBatches2DServiceTest, ACrowdMovesPlaysAndDrawsInACallForEach) {
    add(500);
    std::vector<std::uint32_t> fallen;
    batches.listen(crowd, {.invoke = &hear, .user = &fallen, .release = nullptr}, 0);
    batches.play(crowd, std::array{3U, 7U}, "fall");

    // The sprites that a frame moves allocate nothing.
    const varn::dataview::DataView places = varn::dataview::DataView::allocate(4 * sizeof(float));
    auto* floats = reinterpret_cast<float*>(places.data());
    std::ranges::copy(std::array{1.0F, 2.0F, 3.0F, 4.0F}, floats);
    const std::array fields{static_cast<std::uint32_t>(Client::Field::X), static_cast<std::uint32_t>(Client::Field::Y)};
    std::size_t allocations = 0;
    {
        const test::AllocationTracker tracker;
        batches.setSpeeds(crowd, 0, std::array{2.0F, 0.5F});
        batches.writeFields(crowd, fields, 10, places.handle());
        batches.update(crowd, 0.11F);
        allocations = tracker.getAllocations();
    }
    EXPECT_EQ(allocations, 0U);
    EXPECT_EQ(batches.getState(crowd, 0).source, getSource(2));
    EXPECT_EQ(batches.getState(crowd, 1).source, getSource(0));
    EXPECT_EQ(batches.getState(crowd, 7).source, getSource(3));
    EXPECT_TRUE(fallen.empty());
    batches.update(crowd, 0.11F);
    EXPECT_EQ(fallen, (std::vector<std::uint32_t>{3, 7}));

    batches.seek(crowd, 0, std::array{8'388'608.25});
    EXPECT_EQ(batches.getState(crowd, 0).time, 8'388'608.25);

    // The sprites after those that leave move down with their places.
    batches.remove(crowd, std::array{7U, 0U, 3U});
    EXPECT_EQ(batches.getCount(crowd), 497U);
    EXPECT_EQ(batches.get(crowd, 8).position, math::Vec2(3.0F, 4.0F));

    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(app, [this](core::Engine& engine) {
        engine.getService<Renderer2D>().beginScreen();
        batches.draw(crowd, batches.getDefaultDraw());
    });
    // clang-format on
    EXPECT_EQ(stats.sprites, 497U);
    EXPECT_EQ(stats.drawCalls, 1U);
}

TEST_F(AnimatedBatches2DServiceTest, ACallThatFailsLeavesTheCrowdAsItWas) {
    add(3);
    EXPECT_EQ(readFailure([&] { batches.remove(crowd, std::array{1U, 0U, 1U}); }), "The list of sprites to remove names the sprite 1 twice.");
    EXPECT_EQ(readFailure([&] { batches.play(crowd, std::array{0U, 3U}, "fall"); }), "The animated batch has no sprite 3. It holds 3 sprites, counted from 0.");
    EXPECT_EQ(readFailure([&] { batches.play(crowd, std::array{0U}, "swim"); }), "The animated batch has no animation \"swim\".");
    EXPECT_EQ(readFailure([&] { batches.listen(crowd, {}, 0); }), "A listener of an animated batch needs a callback.");
    EXPECT_EQ(batches.getCount(crowd), 3U);
    EXPECT_EQ(batches.get(crowd, 0).animation, "walk");
    EXPECT_NE(readFailure([&] { batches.step(crowd, 1); }).find("\"update\" moves it"), std::string::npos);
    EXPECT_NE(readFailure([&] { batches.draw(crowd, batches.getDefaultDraw()); }).find("No canvas is active."), std::string::npos);
}

TEST_F(AnimatedBatches2DServiceTest, AStateGraphPlaysOnOneSpriteOfACrowd) {
    add(2);
    const auto graphs = app.engine().getClient<animation::StateGraphsClient>();
    const auto players = app.engine().getClient<animation::StateGraphPlayersClient>();
    const HaylenHandle graph = graphs.create(0, {.document = R"({"parameters": {"health": 1}, "states": {"walk": {"clip": "walk"}, "fall": {"clip": "fall"}}, "transitions": [{"from": "walk", "to": "fall", "when": "health <= 0"}]})"});
    const HaylenHandle player = batches.makeStateGraphPlayer(crowd, 1, graph, 0);
    players.setParameter(player, "health", core::Variant::fromNumber(0.0));
    players.update(player, 0.05F);
    EXPECT_EQ(batches.get(crowd, 0).animation, "walk");
    EXPECT_EQ(batches.get(crowd, 1).animation, "fall");

    // The player holds the crowd, so it goes on after the plugin let the crowd go.
    batches.release(crowd);
    players.update(player, 0.05F);
    EXPECT_EQ(players.getState(player).state, "fall");
}

} // namespace haylen::graphics2d
