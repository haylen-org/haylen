#include <gtest/gtest.h>

#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Sprite3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Shows sprites in a render world and reads the instances that they place there.
class Sprite3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::shared_ptr<Sprite3D> add(Sprite3D::Options options) {
        std::shared_ptr<Sprite3D> sprite = app.engine().getService<Graphics3DPlugin>().createSprite(std::move(options));
        world.addPart(sprite);
        world.prepareParts();
        return sprite;
    }

    // Where a corner of the picture of the instance lands in the world, from the top left at 0 to the bottom right at 1.
    [[nodiscard]] math::Vec3 getCorner(std::size_t index, math::Vec2 corner) const {
        const math::Box3D quad = world.getInstances().meshes[index].getBox();
        const math::Vec3 point{quad.min.x + (quad.max.x - quad.min.x) * corner.x, quad.max.y + (quad.min.y - quad.max.y) * corner.y, 0.0F};
        return world.getInstances().transforms[index].apply(point);
    }

    test::EngineFixture app;
    graphics::Texture sheet = app.engine().getGraphics().createTexture(graphics::Image(64, 32));
    RenderWorld3D world;
};

// The pixels of the picture become meters, the pivot lies at the origin of the transform, and the picture reads its part of the texture from its top left.
TEST_F(Sprite3DTest, PlacesItsPictureInMetersAroundItsPivot) {
    const std::shared_ptr<Sprite3D> sprite = add({.texture = sheet, .frame = {.source = {32.0F, 0.0F, 32.0F, 16.0F}}, .pivot = {0.5F, 1.0F}, .billboard = {.pixelsPerMeter = 16.0F}, .transform = math::Mat4::compose({0.0F, 3.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    ASSERT_EQ(world.size(), 1U);
    EXPECT_EQ(sprite->getSize(), (math::Vec2{2.0F, 1.0F}));
    EXPECT_TRUE(math::Vec3::approximately(getCorner(0, {0.0F, 0.0F}), {-1.0F, 4.0F, 0.0F}));
    EXPECT_TRUE(math::Vec3::approximately(getCorner(0, {1.0F, 1.0F}), {1.0F, 3.0F, 0.0F}));
    EXPECT_EQ(world.getInstances().customData[0], (math::Vec4{0.5F, 0.0F, 0.5F, 0.5F}));
    EXPECT_EQ(world.getInstances().castsShadows[0], 0U);
}

// A frame that an atlas trimmed keeps its place in its original picture, also flipped, and a pivot of its own takes the place of the pivot of the sprite and flips with the picture.
TEST_F(Sprite3DTest, KeepsTrimmedFramesInPlace) {
    const Sprite3D::Frame frame{.source = {0.0F, 0.0F, 10.0F, 20.0F}, .offset = {30.0F, 0.0F}, .originalSize = {40.0F, 40.0F}};
    const std::shared_ptr<Sprite3D> sprite = add({.texture = sheet, .frame = frame, .pivot = {0.0F, 0.0F}, .billboard = {.pixelsPerMeter = 10.0F}});
    EXPECT_EQ(sprite->getSize(), (math::Vec2{4.0F, 4.0F}));
    EXPECT_TRUE(math::Vec3::approximately(getCorner(0, {0.0F, 0.0F}), {3.0F, 0.0F, 0.0F}));
    EXPECT_TRUE(math::Vec3::approximately(getCorner(0, {1.0F, 1.0F}), {4.0F, -2.0F, 0.0F}));

    Sprite3D::Options flipped = sprite->getOptions();
    flipped.flipHorizontal = true;
    sprite->setOptions(flipped);
    world.prepareParts();
    EXPECT_TRUE(math::Vec3::approximately(getCorner(0, {0.0F, 0.0F}), {}));
    EXPECT_EQ(world.getInstances().customData[0], (math::Vec4{10.0F / 64.0F, 0.0F, -10.0F / 64.0F, 20.0F / 32.0F}));

    flipped.flipHorizontal = false;
    flipped.frame.pivot = {40.0F, 20.0F};
    sprite->setOptions(flipped);
    world.prepareParts();
    EXPECT_TRUE(math::Vec3::approximately(getCorner(0, {0.0F, 0.0F}), {-1.0F, 2.0F, 0.0F}));

    flipped.flipHorizontal = true;
    sprite->setOptions(flipped);
    world.prepareParts();
    EXPECT_TRUE(math::Vec3::approximately(getCorner(0, {0.0F, 0.0F}), {0.0F, 2.0F, 0.0F}));
}

// A crowd of one sheet shares its material and its quad, so another frame changes only the numbers of its instance, and a sprite with another look takes a material of its own.
TEST_F(Sprite3DTest, SharesTheMaterialAndTheQuadOfASheet) {
    const std::shared_ptr<Sprite3D> first = add({.texture = sheet, .frame = {.source = {0.0F, 0.0F, 16.0F, 16.0F}}});
    static_cast<void>(add({.texture = sheet, .frame = {.source = {16.0F, 0.0F, 16.0F, 16.0F}}, .color = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}, .billboard = {.pickable = true}}));
    static_cast<void>(add({.texture = sheet, .frame = {.source = {0.0F, 0.0F, 16.0F, 16.0F}}, .billboard = {.lit = true}}));

    const RenderWorld3D::Instances instances = world.getInstances();
    ASSERT_EQ(world.size(), 3U);
    EXPECT_EQ(instances.meshes[0], instances.meshes[1]);
    EXPECT_EQ(instances.materials[0], instances.materials[1]);
    EXPECT_NE(instances.materials[0], instances.materials[2]);
    EXPECT_EQ(instances.tints[1].g, 0.0F);

    const Mesh3D quad = instances.meshes[0];
    first->setFrame({.source = {32.0F, 16.0F, 16.0F, 16.0F}});
    world.prepareParts();
    EXPECT_EQ(world.getInstances().meshes[0], quad);
    EXPECT_EQ(world.getInstances().customData[0], (math::Vec4{0.5F, 0.5F, 0.25F, 0.5F}));
}

// A sprite that faces the camera keeps bounds that hold it however it turns, and one of a size of the screen draws whatever the world knows of its bounds.
TEST_F(Sprite3DTest, BoundsWhatFacesTheCamera) {
    static_cast<void>(add({.texture = sheet, .pivot = {0.0F, 0.0F}, .billboard = {.mode = Billboard3D::Mode::Spherical}}));
    static_cast<void>(add({.texture = sheet, .billboard = {.screenSize = true}}));
    const RenderWorld3D::Instances instances = world.getInstances();
    ASSERT_EQ(world.size(), 2U);
    EXPECT_GE(instances.bounds[0].radius, math::Vec2(0.64F, 0.32F).getLength() * 0.999F);
    EXPECT_EQ(instances.culled[0], 1U);
    EXPECT_EQ(instances.culled[1], 0U);
}

// A ray meets a pickable sprite where the person sees it, turned to the viewer or at its size on the screen, and tells the place in its texture, while it passes a sprite that is not pickable and one of a size of the screen without a camera to measure it by.
TEST_F(Sprite3DTest, MeetsRaysWhereThePersonSeesIt) {
    const Sprite3D::Frame right{.source = {32.0F, 0.0F, 32.0F, 32.0F}};
    const math::Ray3D front{{0.25F, 0.0F, 5.0F}, {0.0F, 0.0F, -1.0F}};
    const math::Ray3D side{{5.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}};
    const std::shared_ptr<Sprite3D> sprite = add({.texture = sheet, .frame = right, .billboard = {.pixelsPerMeter = 32.0F}});
    EXPECT_FALSE(world.raycast(front, {}).has_value());

    Sprite3D::Options options = sprite->getOptions();
    options.billboard.pickable = true;
    sprite->setOptions(options);
    world.prepareParts();
    const std::optional<RenderWorld3D::Hit> hit = world.raycast(front, {});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(world.findPart(hit->instance), sprite);
    EXPECT_NEAR(hit->distance, 5.0F, 1e-5F);
    EXPECT_NEAR(hit->uv.x, 0.875F, 1e-5F);
    EXPECT_NEAR(hit->uv.y, 0.5F, 1e-5F);
    EXPECT_FALSE(world.raycast(side, {}).has_value());

    options.billboard.mode = Billboard3D::Mode::Spherical;
    sprite->setOptions(options);
    world.prepareParts();
    EXPECT_TRUE(world.raycast(side, {}).has_value());

    // From 10 meters, a view of 100 points and a right angle spans 20 meters, so the 32 points of the sprite span 6.4 meters.
    options.billboard.screenSize = true;
    sprite->setOptions(options);
    world.prepareParts();
    Camera3D camera;
    camera.position = {0.0F, 0.0F, 10.0F};
    camera.fieldOfView = math::Math::kPi * 0.5F;
    const RenderWorld3D::RaycastOptions seen{.camera = &camera, .viewSize = {100.0F, 100.0F}};
    EXPECT_FALSE(world.raycast(front, {}).has_value());
    EXPECT_TRUE(world.raycast({{3.1F, 0.0F, 5.0F}, {0.0F, 0.0F, -1.0F}}, seen).has_value());
    EXPECT_FALSE(world.raycast({{3.3F, 0.0F, 5.0F}, {0.0F, 0.0F, -1.0F}}, seen).has_value());
}

// A sprite that holds still costs nothing, one that leaves takes its instance along, and it may join a world again.
TEST_F(Sprite3DTest, LeavesTheWorldAndJoinsItAgain) {
    const std::shared_ptr<Sprite3D> sprite = add({.texture = sheet});
    {
        const test::AllocationTracker tracker;
        world.prepareParts();
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    world.removePart(*sprite);
    EXPECT_EQ(world.size(), 0U);
    EXPECT_FALSE(sprite->isInWorld());

    world.addPart(sprite);
    world.prepareParts();
    EXPECT_EQ(world.size(), 1U);
}

TEST_F(Sprite3DTest, RefusesValuesThatDrawNoPicture) {
    const std::shared_ptr<Sprite3D> sprite = add({.texture = sheet});
    Graphics3DPlugin& graphics = app.engine().getService<Graphics3DPlugin>();
    EXPECT_THROW(static_cast<void>(graphics.createSprite({})), std::invalid_argument);
    EXPECT_THROW(sprite->setFrame({.source = {40.0F, 0.0F, 32.0F, 16.0F}}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createSprite({.texture = sheet, .size = {-1.0F, 0.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createSprite({.texture = sheet, .alphaCutoff = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createSprite({.texture = sheet, .billboard = {.pixelsPerMeter = 0.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createSprite({.texture = sheet, .rotation = std::numeric_limits<float>::infinity()})), std::invalid_argument);
    EXPECT_TRUE(sprite->getOptions().frame.source.isEmpty());
}

} // namespace haylen::graphics3d
