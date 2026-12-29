#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/math/Insets.hpp"
#include "support/EngineFixture.hpp"
#include "support/SpriteAtlasFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::animation2d {

TEST(SpriteAtlas2DTest, ReadsArrayFramesTagsAndSlices) {
    test::EngineFixture fixture;
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(64, 32));
    const auto document = nlohmann::ordered_json::parse(test::SpriteAtlasFiles::kTaggedAtlas);
    const SpriteAtlas2D atlas = SpriteAtlas2D::parse(document, texture);

    EXPECT_EQ(SpriteAtlas2D::imagePath(document), "hero.png");
    EXPECT_EQ(atlas.getFrameNames(), (std::vector<std::string>{"hero 0", "hero 1", "hero 2", "panel"}));
    EXPECT_EQ(atlas.getFrame("hero 0").offset, haylen::math::Vec2(4.0F, 0.0F));
    EXPECT_EQ(atlas.getFrame("hero 0").originalSize, haylen::math::Vec2(16.0F, 16.0F));
    EXPECT_FLOAT_EQ(atlas.getFrame("hero 1").duration, 0.2F);
    EXPECT_TRUE(atlas.hasFrame("panel"));

    EXPECT_EQ(atlas.getAnimationNames(), (std::vector<std::string>{"back", "bounce", "hit", "walk"}));
    EXPECT_NEAR(atlas.getAnimation("walk").getDuration(), 0.4, 1e-6);
    EXPECT_EQ(atlas.getAnimation("back").frames.front().source.x, 24.0F);
    EXPECT_EQ(atlas.getAnimation("bounce").loop, animation::Loop::PingPong);
    EXPECT_EQ(atlas.getAnimation("hit").loop, animation::Loop::Once);
    EXPECT_TRUE(atlas.hasAnimation("walk"));

    EXPECT_EQ(atlas.getSliceNames(), (std::vector<std::string>{"panel"}));
    EXPECT_EQ(atlas.getSlice("panel").borders, (haylen::math::Insets{.left = 4.0F, .top = 4.0F, .right = 4.0F, .bottom = 4.0F}));
    EXPECT_TRUE(atlas.hasSlice("panel"));
    EXPECT_FALSE(atlas.hasSlice("marker"));

    const SpriteAnimation2D custom = atlas.animationFromFrames({"hero 2", "hero 0"}, 4.0F, animation::Loop::Once);
    EXPECT_NEAR(custom.getDuration(), 0.5, 1e-6);

    EXPECT_THROW(static_cast<void>(atlas.getFrame("missing")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(atlas.getAnimation("missing")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(atlas.getSlice("missing")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(atlas.animationFromFrames({}, 4.0F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(SpriteAtlas2D::parse(document, haylen::graphics::Texture{})), std::invalid_argument);
}

// Slice bounds are relative to the untrimmed canvas of their frame, so a trimmed frame moves its slice by the pixels it dropped.
TEST(SpriteAtlas2DTest, PlacesTheSlicesOfTrimmedFramesInTheSheet) {
    test::EngineFixture fixture;
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(64, 32));
    // clang-format off
    const auto trimmed = [](const char* bounds) {
        return nlohmann::ordered_json::parse(std::string(R"({
            "frames": [{"filename": "panel", "frame": {"x": 40, "y": 10, "w": 20, "h": 12}, "trimmed": true, "spriteSourceSize": {"x": 2, "y": 3, "w": 20, "h": 12}, "sourceSize": {"w": 24, "h": 18}}],
            "meta": {"image": "ui.png", "slices": [{"name": "panel", "keys": [{"frame": 0, "bounds": )") + bounds + R"(, "center": {"x": 4, "y": 4, "w": 10, "h": 4}}]}]}
        })");
    };
    // clang-format on

    const SpriteAtlas2D atlas = SpriteAtlas2D::parse(trimmed(R"({"x": 4, "y": 3, "w": 18, "h": 12})"), texture);
    const SpriteAtlas2D::Slice& slice = atlas.getSlice("panel");
    EXPECT_EQ(slice.source, (haylen::math::Rect2D{42.0F, 10.0F, 18.0F, 12.0F}));
    EXPECT_EQ(slice.borders, (haylen::math::Insets{.left = 4.0F, .top = 4.0F, .right = 4.0F, .bottom = 4.0F}));
    EXPECT_THROW(static_cast<void>(SpriteAtlas2D::parse(trimmed(R"({"x": 0, "y": 0, "w": 24, "h": 18})"), texture)), std::invalid_argument);

    // A center that reaches past the bounds of its slice leaves no room for its borders.
    try {
        static_cast<void>(SpriteAtlas2D::parse(trimmed(R"({"x": 4, "y": 3, "w": 10, "h": 6})"), texture));
        FAIL() << "A center past the bounds of its slice was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The center of the slice \"panel\" must lie inside its bounds.");
    }
}

TEST(SpriteAtlas2DTest, ReadsHashFramesAndRejectsUnsupportedData) {
    test::EngineFixture fixture;
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(32, 32));

    const SpriteAtlas2D hash = SpriteAtlas2D::parse(nlohmann::ordered_json::parse(R"({"frames": {"a.png": {"frame": {"x": 0, "y": 0, "w": 8, "h": 8}}, "b.png": {"frame": {"x": 8, "y": 0, "w": 8, "h": 8}}}, "meta": {"image": "sheet.png"}})"), texture);
    EXPECT_EQ(hash.getFrameNames().size(), 2U);
    EXPECT_EQ(hash.getFrame("b.png").source.x, 8.0F);
    EXPECT_TRUE(hash.getAnimationNames().empty());

    const auto parse = [&texture](const char* text) { return SpriteAtlas2D::parse(nlohmann::ordered_json::parse(text), texture); };
    EXPECT_THROW(static_cast<void>(parse(R"({"frames": {"a": {"frame": {"x": 0, "y": 0, "w": 8, "h": 8}, "rotated": true}}})")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(parse(R"({"frames": [{"filename": "a", "frame": {"x": 0, "y": 0, "w": 8, "h": 8}}], "meta": {"frameTags": [{"name": "t", "from": 0, "to": 3}]}})")), std::out_of_range);
    EXPECT_THROW(static_cast<void>(parse(R"({"frames": [{"filename": "a", "frame": {"x": 0, "y": 0, "w": 8, "h": 8}}], "meta": {"frameTags": [{"name": "t", "from": 0, "to": 0, "direction": "sideways"}]}})")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(parse(R"({"frames": [{"filename": "a", "frame": {"x": 0, "y": 0, "w": 8, "h": 8}}], "meta": {"frameTags": [{"name": "t", "from": 0, "to": 0, "repeat": "3"}]}})")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(parse(R"({"frames": [{"filename": "a", "frame": {"x": 0, "y": 0, "w": 8, "h": 8}}], "meta": {"frameTags": [{"name": "t", "from": 0, "to": 0}, {"name": "t", "from": 0, "to": 0}]}})")), std::invalid_argument);
}

TEST(SpriteAtlas2DTest, KeepsHashFramesInFileOrder) {
    // Frames named `hero 0` to `hero 11` keep the order of the file, where `hero 10` comes after `hero 9`, because frame tags count positions in it.
    std::string frames;
    for (int index = 0; index < 12; ++index) {
        frames += (index == 0 ? "" : ", ") + std::string(R"("hero )") + std::to_string(index) + R"(": {"frame": {"x": )" + std::to_string(index * 8) + R"(, "y": 0, "w": 8, "h": 8}})";
    }

    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(96, 8, 0xFFFFFFFFU);
    test::EngineFixture fixture({{"content/hero.json", R"({"frames": {)" + frames + R"(}, "meta": {"image": "hero.png", "frameTags": [{"name": "walk", "from": 0, "to": 11}]}})"}, {"content/hero.png", std::string(image.begin(), image.end())}});

    const auto atlas = fixture.engine().getAssets().load<std::shared_ptr<SpriteAtlas2D>>("spriteAtlas2d", "hero.json");
    EXPECT_EQ(atlas->getFrameNames()[10], "hero 10");
    const SpriteAnimation2D& walk = atlas->getAnimation("walk");
    ASSERT_EQ(walk.frames.size(), 12U);

    for (std::size_t index = 0; index < walk.frames.size(); ++index) {
        EXPECT_EQ(walk.frames[index].source.x, static_cast<float>(index * 8)) << index;
    }
}

TEST(SpriteAtlas2DTest, LoadsThroughAssetsAndSharesItsTexture) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 32, 0xFFFFFFFFU);
    test::EngineFixture fixture({{"content/ui/hero.json", test::SpriteAtlasFiles::kTaggedAtlas}, {"content/ui/hero.png", std::string(image.begin(), image.end())}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();

    const auto atlas = assets.load<std::shared_ptr<SpriteAtlas2D>>("spriteAtlas2d", "ui/hero.json");
    EXPECT_EQ(atlas->getTexture(), assets.load<graphics::Texture>("texture", "ui/hero.png"));
    EXPECT_EQ(assets.load<std::shared_ptr<SpriteAtlas2D>>("spriteAtlas2d", "ui/hero.json", {{"filter", "nearest"}}), atlas);

    const haylen::assets::Handle<std::shared_ptr<SpriteAtlas2D>> loading = assets.loadAsync<std::shared_ptr<SpriteAtlas2D>>("spriteAtlas2d", "ui/hero.json", {.options = {{"filter", "linear"}}});
    ASSERT_TRUE(fixture.frameUntil([&loading] { return loading.getState() != haylen::assets::LoadState::Loading; }));
    const std::shared_ptr<SpriteAtlas2D> smooth = loading.get();
    EXPECT_NE(smooth, atlas);
    EXPECT_EQ(smooth->getTexture(), assets.load<graphics::Texture>("texture", "ui/hero.png", graphics::TextureAssetOptions::write({.filter = haylen::graphics::Texture::Filter::Linear})));

    const haylen::assets::Handle<std::shared_ptr<SpriteAtlas2D>> missing = assets.loadAsync<std::shared_ptr<SpriteAtlas2D>>("spriteAtlas2d", "ui/missing.json");
    ASSERT_TRUE(fixture.frameUntil([&missing] { return missing.getState() != haylen::assets::LoadState::Loading; }));
    ASSERT_NE(missing.getError(), nullptr);
    EXPECT_EQ(missing.getError()->getProblem(), haylen::assets::LoadError::Problem::NotFound);
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<SpriteAtlas2D>>("spriteAtlas2d", "ui/hero.json", {{"scale", 2}})), haylen::assets::LoadError);
}

} // namespace haylen::animation2d
