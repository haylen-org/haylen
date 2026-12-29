#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "GaitsPlugin.h"
#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteAnimators2DClient.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/animation/SpriteAtlases2DClient.hpp"
#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::animation2d {

// Plugins of every language play the frames of atlases through `haylen.animation2d.SpriteAnimators2D` and show them in the sprites of 2D nodes, such as the gaits of a plugin of C.
class SpriteAnimators2DServiceTest : public ::testing::Test {
  protected:
    static constexpr math::Rect2D kStand{0.0F, 0.0F, 16.0F, 32.0F};
    static constexpr math::Rect2D kStride{16.0F, 0.0F, 16.0F, 32.0F};
    static constexpr math::Rect2D kStep{32.0F, 0.0F, 16.0F, 32.0F};

    void SetUp() override {
        const std::shared_ptr<SpriteAtlas2D> made = makeAtlas();
        atlas = app.engine().getClient<SpriteAtlases2DClient>().fromInstance({.type = app.engine().getTypes().get<SpriteAtlas2D>().getId(), .pointer = made.get()}, 0);
    }

    // An atlas whose walk has two frames of a tenth of a second, the second with a step and the box of a kick.
    [[nodiscard]] std::shared_ptr<SpriteAtlas2D> makeAtlas() {
        const graphics::Texture sheet = app.engine().getGraphics().createTexture(graphics::Image(48, 32));
        const SpriteFrame2D stand{.source = kStand, .originalSize = kStand.getSize()};
        const SpriteFrame2D stride{.source = kStride, .originalSize = kStride.getSize()};
        const SpriteFrame2D step{.source = kStep, .originalSize = kStep.getSize(), .boxes = {{.name = "kick", .area = {12.0F, 8.0F, 4.0F, 8.0F}}}, .events = {"step"}};
        return std::make_shared<SpriteAtlas2D>(SpriteAtlas2D::assemble(sheet, {{"stand", stand}, {"stride", stride}, {"step", step}}, {{"stand", {.texture = sheet, .frames = {stand}}}, {"walk", {.texture = sheet, .frames = {stride, step}}}}));
    }

    [[nodiscard]] math::Rect2D getShown() {
        return app.engine().getService<graphics2d::Graphics2DPlugin>().getSprite(sprite).source;
    }

    static void collect(void* user, const void* item) {
        static_cast<std::vector<math::Rect2D>*>(user)->push_back(SpriteAnimators2DClient::Box::fromC(*static_cast<const HaylenAnimation2DSpriteAnimators2DBox*>(item)).area);
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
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

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-gaits", .entry = &haylen_plugin_c_gaits}}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    nodes2d::Node2D hero = tree->add({.name = "Hero"});
    nodes::Component sprite = hero.addComponent(app.engine().getService<graphics2d::Graphics2DPlugin>().getSpriteType());
    SpriteAnimators2DClient animators = app.engine().getClient<SpriteAnimators2DClient>();
    HaylenHandle atlas = 0;
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(SpriteAnimators2DServiceTest, ANodeShowsTheFramesOfTheAnimatorOfAPlugin) {
    const HaylenObject object = app.engine().findObject(core::Names::intern(TEST_GAITS_SERVICE));
    const auto& gaits = *static_cast<const TestGaitsTable*>(object.table);
    ASSERT_EQ(gaits.playOnSprite(object.self, tree->getKey(), hero.getKey(), atlas, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(1, 0.05);
    EXPECT_EQ(getShown(), kStand);

    ASSERT_EQ(gaits.setSpeed(object.self, 2.0, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(1, 0.05);
    EXPECT_EQ(getShown(), kStride);
    app.frames(2, 0.04);
    EXPECT_EQ(getShown(), kStep);
    EXPECT_EQ(gaits.countSteps(object.self), 1U);
}

TEST_F(SpriteAnimators2DServiceTest, TheBoxesOfAFrameFollowTheSpriteThatShowsIt) {
    const HaylenHandle animator = animators.create(0, {.atlas = atlas});
    EXPECT_NE(readFailure([&] { static_cast<void>(animators.getFrame(animator)); }).find("Play an animation first."), std::string::npos);
    animators.play(animator, "walk");
    animators.setTime(animator, 0.15);

    // The frame stands on its middle, so its box lies to the right of the origin.
    std::vector<math::Rect2D> boxes;
    animators.getBoxes(animator, 0, 0, {.write = &collect, .user = &boxes});
    ASSERT_EQ(boxes.size(), 1U);
    EXPECT_EQ(boxes.front(), (math::Rect2D{4.0F, -8.0F, 4.0F, 8.0F}));

    const auto& graphics = app.engine().getService<graphics2d::Graphics2DPlugin>();
    graphics2d::Sprite2D mirrored = graphics.getSprite(sprite);
    mirrored.flip.horizontal = true;
    graphics.setSprite(sprite, mirrored);
    animators.show(animator, tree->getKey(), hero.getKey());
    boxes.clear();
    animators.getBoxes(animator, tree->getKey(), hero.getKey(), {.write = &collect, .user = &boxes});
    ASSERT_EQ(boxes.size(), 1U);
    EXPECT_EQ(boxes.front(), (math::Rect2D{-8.0F, -8.0F, 4.0F, 8.0F}));

    EXPECT_NE(readFailure([&] { animators.step(animator, 1); }).find("counts seconds"), std::string::npos);
    EXPECT_NE(readFailure([&] { animators.play(animator, "swim"); }).find("swim"), std::string::npos);

    // The time of an animation that repeats grows for as long as it plays, and a plugin puts it back as it read it.
    animators.setTime(animator, 8'388'608.25);
    EXPECT_EQ(animators.getState(animator).time, 8'388'608.25);
    animators.release(animator);
}

} // namespace haylen::animation2d
