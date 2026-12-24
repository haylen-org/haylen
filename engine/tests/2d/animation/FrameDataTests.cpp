#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteAnimator2D.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/graphics/AtlasRegion2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/graphics/Image.hpp"
#include "support/EngineFixture.hpp"
#include "support/SpriteAtlasFiles.hpp"

namespace haylen::animation2d {

class FrameData2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static SpriteAtlas2D parseAtlas(test::EngineFixture& fixture) {
        return SpriteAtlas2D::parse(nlohmann::ordered_json::parse(test::SpriteAtlasFiles::kPunchAtlas), fixture.engine().getGraphics().createTexture(graphics::Image(128, 32)));
    }

    // An animation of four frames of a tenth of a second, or of one, two, three and four ticks.
    [[nodiscard]] static SpriteAnimation2D makeStrip(const graphics::Texture& texture, animation::Loop loop, bool ticks) {
        SpriteAnimation2D animation{.texture = texture, .loop = loop};
        for (std::uint32_t index = 0; index < 4; ++index) {
            animation.frames.push_back({.source = {static_cast<float>(index) * 16.0F, 0.0F, 16.0F, 16.0F}, .originalSize = {16.0F, 16.0F}, .duration = 0.1F, .ticks = ticks ? index + 1 : 0, .events = {"enter" + std::to_string(index)}});
        }

        return animation;
    }
};

TEST_F(FrameData2DTest, ReadsBoxesPointsPivotsAndEventsFromAtlases) {
    test::EngineFixture fixture;
    const SpriteAtlas2D atlas = parseAtlas(fixture);

    EXPECT_EQ(atlas.getFrame("punch 0").findBox("hit"), nullptr);
    ASSERT_NE(atlas.getFrame("punch 1").findBox("hit"), nullptr);
    EXPECT_EQ(atlas.getFrame("punch 1").findBox("hit")->area, (math::Rect2D{20.0F, 8.0F, 10.0F, 6.0F}));
    EXPECT_NE(atlas.getFrame("punch 2").findBox("hit"), nullptr);
    EXPECT_EQ(atlas.getFrame("punch 3").findBox("hit"), nullptr);
    EXPECT_EQ(atlas.getFrame("punch 2").pivot, math::Vec2(16.0F, 30.0F));
    EXPECT_FALSE(atlas.getFrame("punch 0").pivot.has_value());
    const auto* hand = atlas.getFrame("punch 3").findPoint("hand");
    ASSERT_NE(hand, nullptr);
    EXPECT_EQ(hand->position, math::Vec2(20.0F, 14.0F));
    EXPECT_EQ(atlas.getFrame("punch 1").events, (std::vector<std::string>{"swing", "whoosh"}));
    EXPECT_FALSE(atlas.hasSlice("hit"));

    // Tags copy the frames with their data.
    EXPECT_EQ(atlas.getAnimation("punch").frames[3].events, (std::vector<std::string>{"recover"}));
    EXPECT_NE(atlas.getAnimation("punch").frames[1].findBox("hit"), nullptr);
}

// A frame that reaches past the image of the atlas would draw pixels the image does not hold, so the atlas refuses it.
TEST_F(FrameData2DTest, RefusesFramesOutsideTheImageOfTheAtlas) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(64, 32));
    // clang-format off
    const auto parse = [&](const char* frame) {
        return SpriteAtlas2D::parse(nlohmann::ordered_json::parse(std::string(R"({"frames": {"grip": {"frame": )") + frame + "}}}"), texture);
    };
    // clang-format on
    EXPECT_NO_THROW(static_cast<void>(parse(R"({"x": 32, "y": 0, "w": 32, "h": 32})")));

    for (const char* frame : {R"({"x": 32, "y": 2, "w": 32, "h": 32})", R"({"x": 40, "y": 0, "w": 32, "h": 32})", R"({"x": -1, "y": 0, "w": 8, "h": 8})", R"({"x": 0, "y": 0, "w": 0, "h": 8})"}) {
        SCOPED_TRACE(frame);

        try {
            static_cast<void>(parse(frame));
            ADD_FAILURE() << "The atlas took a frame outside its image.";
        } catch (const std::invalid_argument& error) {
            EXPECT_STREQ(error.what(), "The frame \"grip\" of the atlas must lie inside its image of 64 by 32 pixels, with an area.");
        }
    }
}

TEST_F(FrameData2DTest, RunsTheEventsOfEveryFrameItPassesInOrder) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(64, 16));
    SpriteAnimator2D animator;
    animator.add("loop", makeStrip(texture, animation::Loop::Loop, false));
    animator.add("bounce", makeStrip(texture, animation::Loop::PingPong, false));
    std::vector<std::string> heard;
    core::Connection listener = animator.eventFired.connect([&heard](std::string_view animation, std::string_view event, std::size_t frame) { heard.push_back(std::string(animation) + ":" + std::string(event) + ":" + std::to_string(frame)); });

    animator.play("loop");
    animator.update(0.25F);
    EXPECT_EQ(heard, (std::vector<std::string>{"loop:enter0:0", "loop:enter1:1", "loop:enter2:2"}));

    // A long update wraps around and enters the first frame again.
    heard.clear();
    animator.update(0.2F);
    EXPECT_EQ(heard, (std::vector<std::string>{"loop:enter3:3", "loop:enter0:0"}));

    heard.clear();
    animator.play("bounce");
    animator.update(0.65F);
    EXPECT_EQ(heard, (std::vector<std::string>{"bounce:enter0:0", "bounce:enter1:1", "bounce:enter2:2", "bounce:enter3:3", "bounce:enter2:2", "bounce:enter1:1", "bounce:enter0:0"}));

    // A callback that switches animations stops the events of the old one.
    heard.clear();
    listener.disconnect();
    // clang-format off
    animator.eventFired.connect([&](std::string_view animation, std::string_view event, std::size_t) {
        heard.push_back(std::string(animation) + ":" + std::string(event));

        if (event == "enter1") {
            animator.play("bounce", true);
        }
    });
    // clang-format on
    animator.play("loop", true);
    animator.update(0.35F);
    EXPECT_EQ(heard, (std::vector<std::string>{"loop:enter0", "loop:enter1"}));
    EXPECT_EQ(animator.getCurrent(), "bounce");
}

TEST_F(FrameData2DTest, StepsTickAnimationsExactly) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(64, 16));
    SpriteAnimator2D animator;
    animator.add("combo", makeStrip(texture, animation::Loop::Loop, true));
    animator.add("idle", makeStrip(texture, animation::Loop::Loop, false));
    animator.play("combo");

    // The frames last 1, 2, 3 and 4 ticks, so a pass takes 10 steps and every frame starts on its own step.
    std::vector<std::size_t> starts;
    std::size_t previous = 99;
    for (int step = 0; step < 10000; ++step) {
        if (animator.getFrame() != previous) {
            previous = animator.getFrame();

            if (step < 10) {
                starts.push_back(static_cast<std::size_t>(step));
            }
        }

        animator.step(1);
    }

    EXPECT_EQ(starts, (std::vector<std::size_t>{0, 1, 3, 6}));
    EXPECT_EQ(animator.getFrame(), 0U);
    EXPECT_DOUBLE_EQ(animator.getTime(), 10000.0);

    try {
        animator.update(0.1F);
        FAIL();
    } catch (const std::logic_error& error) {
        EXPECT_STREQ(error.what(), "The animation \"combo\" counts ticks, so it advances with \"step\".");
    }

    animator.play("idle");
    EXPECT_THROW(animator.step(1), std::logic_error);

    SpriteAnimation2D mixed = makeStrip(texture, animation::Loop::Loop, true);
    mixed.frames[2].ticks = 0;
    EXPECT_THROW(animator.add("mixed", mixed), std::invalid_argument);
}

TEST_F(FrameData2DTest, PlacesBoxesAndPointsWithTheSprite) {
    test::EngineFixture fixture;
    const SpriteAtlas2D atlas = parseAtlas(fixture);
    SpriteAnimator2D animator;
    animator.add("punch", atlas.getAnimation("punch"));
    animator.play("punch");
    animator.update(0.15F);
    ASSERT_EQ(animator.getFrame(), 1U);
    ASSERT_NE(animator.getShownFrame(), nullptr);
    const graphics2d::AtlasRegion2D region(*animator.getShownFrame());

    // The trimmed frame keeps its pivot on the feet, and a flip mirrors it inside the quad.
    graphics2d::Sprite2D sprite{.position = {100.0F, 200.0F}};
    region.apply(sprite, atlas.getTexture(), animator.pivot);
    EXPECT_EQ(sprite.pivot, math::Vec2(8.0F / 24.0F, 30.0F / 32.0F));
    const std::optional<math::Rect2D> box = region.getBox("hit", sprite);
    ASSERT_TRUE(box.has_value());
    EXPECT_FLOAT_EQ(box->x, 104.0F);
    EXPECT_FLOAT_EQ(box->y, 178.0F);
    EXPECT_FLOAT_EQ(box->width, 10.0F);

    sprite.flip.horizontal = true;
    region.apply(sprite, atlas.getTexture(), animator.pivot);
    const std::optional<math::Rect2D> mirrored = region.getBox("hit", sprite);
    ASSERT_TRUE(mirrored.has_value());
    EXPECT_FLOAT_EQ(mirrored->x, 86.0F);
    EXPECT_FLOAT_EQ(mirrored->getRight(), 96.0F);

    // A quarter turn and a double scale turn the hand around the feet.
    sprite.flip.horizontal = false;
    region.apply(sprite, atlas.getTexture(), animator.pivot);
    sprite.rotation = std::numbers::pi_v<float> * 0.5F;
    sprite.scale = {2.0F, 2.0F};
    const std::optional<math::Vec2> hand = region.getPoint("hand", sprite);
    ASSERT_TRUE(hand.has_value());
    EXPECT_NEAR(hand->x, 100.0F + 32.0F, 1.0e-3F);
    EXPECT_NEAR(hand->y, 200.0F + 8.0F, 1.0e-3F);
    EXPECT_FALSE(region.getBox("guard", sprite).has_value());
}

} // namespace haylen::animation2d
