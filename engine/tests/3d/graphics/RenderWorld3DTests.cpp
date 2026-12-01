#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

// Keeps mesh instances and lights in a render world: handles that outlive removals, contiguous arrays, the spheres that culling reads, the list of what changed for the renderer and the checks of lights.
class RenderWorld3DTest : public ::testing::Test {
  protected:
    static constexpr math::Color kRed{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    static constexpr math::Color kGreen{.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F};
    static constexpr math::Color kBlue{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F};

    void SetUp() override {
        MeshData3D data;
        data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
        data.indices = {0, 1, 2};
        mesh = Mesh3D::create(device, data);
        material = Material3D::create();
    }

    [[nodiscard]] static math::Mat4 placedAt(float x, math::Vec3 scale = {1.0F, 1.0F, 1.0F}) {
        return math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), scale);
    }

    [[nodiscard]] MeshInstance3D addAt(float x) {
        return world.add({.mesh = mesh, .materials = {material}, .transform = placedAt(x)});
    }

    [[nodiscard]] std::vector<std::uint32_t> changedPlaces() const {
        std::vector<std::uint32_t> places(world.getChanged().begin(), world.getChanged().end());
        std::ranges::sort(places);
        return places;
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    graphics::Device device{std::make_unique<gpu::NullDevice>(), jobs};
    Mesh3D mesh;
    Material3D material;
    RenderWorld3D world;
};

TEST_F(RenderWorld3DTest, KeepsInstancesContiguousAndHandlesStable) {
    const MeshInstance3D first = addAt(1.0F);
    const MeshInstance3D second = addAt(2.0F);
    const MeshInstance3D third = addAt(3.0F);

    world.remove(first);
    EXPECT_FALSE(world.contains(first));
    ASSERT_EQ(world.size(), 2U);
    EXPECT_FLOAT_EQ(world.getTransform(third).getTranslation().x, 3.0F);
    EXPECT_FLOAT_EQ(world.getTransform(second).getTranslation().x, 2.0F);
    EXPECT_FLOAT_EQ(world.getInstances().transforms[0].getTranslation().x, 3.0F);

    // The slot of the removed instance serves the next one under a new generation, so the old handle names nothing.
    const MeshInstance3D fourth = addAt(4.0F);
    EXPECT_EQ(fourth.slot, first.slot);
    EXPECT_NE(fourth.generation, first.generation);
    EXPECT_FALSE(world.contains(first));
    EXPECT_THROW(static_cast<void>(world.getTransform(first)), std::invalid_argument);
    world.remove(first);
    EXPECT_EQ(world.size(), 3U);
}

TEST_F(RenderWorld3DTest, ListsEachChangedPlaceOnceUntilTheRendererTakesThem) {
    const MeshInstance3D first = addAt(1.0F);
    const MeshInstance3D second = addAt(2.0F);
    const MeshInstance3D third = addAt(3.0F);
    EXPECT_EQ(changedPlaces(), (std::vector<std::uint32_t>{0, 1, 2}));

    world.clearChanged();
    world.setTint(second, kRed);
    world.setTransform(second, placedAt(5.0F));
    world.setLayers(first, 2);
    world.setVisible(first, false);
    EXPECT_EQ(changedPlaces(), (std::vector<std::uint32_t>{1}));

    // A removal moves the last instance into the place it leaves, which then changed, and never lists a place past the end.
    world.clearChanged();
    world.setTint(third, kBlue);
    world.remove(first);
    EXPECT_EQ(changedPlaces(), (std::vector<std::uint32_t>{0}));
    EXPECT_EQ(world.getTint(third), kBlue);

    world.clearChanged();
    world.setTint(third, kGreen);
    world.remove(second);
    EXPECT_EQ(changedPlaces(), (std::vector<std::uint32_t>{0}));
    world.remove(third);
    EXPECT_TRUE(world.getChanged().empty());
}

TEST_F(RenderWorld3DTest, PlacesTheSphereOfTheMeshByTheTransform) {
    const MeshInstance3D instance = addAt(2.0F);
    const math::Sphere local = mesh.getSphere();

    world.setTransform(instance, placedAt(2.0F, {1.0F, 3.0F, 1.0F}));
    const math::Sphere& placed = world.getBounds(instance);
    EXPECT_FLOAT_EQ(placed.center.x, local.center.x + 2.0F);
    EXPECT_FLOAT_EQ(placed.center.y, local.center.y * 3.0F);
    EXPECT_FLOAT_EQ(placed.radius, local.radius * 3.0F);
}

TEST_F(RenderWorld3DTest, PlacesManyInstancesOrNoneOfThem) {
    const MeshInstance3D first = addAt(0.0F);
    const MeshInstance3D second = addAt(0.0F);
    const std::array instances{first, second};
    const std::array transforms{placedAt(1.0F), placedAt(2.0F)};
    world.setTransforms(instances, transforms);
    EXPECT_FLOAT_EQ(world.getTransform(second).getTranslation().x, 2.0F);

    world.remove(first);
    const std::array refused{placedAt(7.0F), placedAt(8.0F)};
    EXPECT_THROW(world.setTransforms(instances, refused), std::invalid_argument);
    EXPECT_FLOAT_EQ(world.getTransform(second).getTranslation().x, 2.0F);
    EXPECT_THROW(world.setTransforms(instances, std::span(refused).first(1)), std::invalid_argument);
}

TEST_F(RenderWorld3DTest, RefusesInstancesWithoutAMeshOrMaterialsOrWithAnInfiniteTransform) {
    EXPECT_THROW(static_cast<void>(world.add({.materials = {material}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.add({.mesh = mesh})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.add({.mesh = mesh, .materials = {material, Material3D()}})), std::invalid_argument);

    const math::Mat4 infinite = placedAt(std::numeric_limits<float>::infinity());
    EXPECT_THROW(static_cast<void>(world.add({.mesh = mesh, .materials = {material}, .transform = infinite})), std::invalid_argument);
    EXPECT_EQ(world.size(), 0U);
}

TEST_F(RenderWorld3DTest, KeepsLightsContiguousWithStableHandlesAndDirectionsOfLengthOne) {
    const LightInstance3D sun = world.addLight({.direction = {0.0F, -3.0F, 4.0F}});
    const LightInstance3D lamp = world.addLight({.type = RenderWorld3D::LightType::Point, .intensity = 800.0F, .position = {1.0F, 2.0F, 3.0F}});
    EXPECT_FLOAT_EQ(world.getLight(sun).direction.y, -0.6F);
    EXPECT_FLOAT_EQ(world.getLight(sun).direction.z, 0.8F);

    world.removeLight(sun);
    EXPECT_FALSE(world.containsLight(sun));
    ASSERT_EQ(world.getLightCount(), 1U);
    EXPECT_FLOAT_EQ(world.getLights()[0].intensity, 800.0F);

    RenderWorld3D::LightOptions moved = world.getLight(lamp);
    moved.position = {4.0F, 0.0F, 0.0F};
    world.setLight(lamp, moved);
    EXPECT_FLOAT_EQ(world.getLights()[0].position.x, 4.0F);

    // The slot of the removed light serves the next one under a new generation, so the old handle names nothing.
    const LightInstance3D next = world.addLight({});
    EXPECT_EQ(next.slot, sun.slot);
    EXPECT_NE(next.generation, sun.generation);
    EXPECT_THROW(static_cast<void>(world.getLight(sun)), std::invalid_argument);
    world.removeLight(sun);
    EXPECT_EQ(world.getLightCount(), 2U);
}

// A refused light leaves the world as it was, and a refused change keeps the light as it was.
TEST_F(RenderWorld3DTest, RefusesLightsThatCannotShine) {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(static_cast<void>(world.addLight({.intensity = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.color = {.r = kNan}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.position = {kNan, 0.0F, 0.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.direction = {0.0F, 0.0F, 0.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.range = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.innerConeAngle = 0.5F, .outerConeAngle = 0.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.outerConeAngle = 2.0F})), std::invalid_argument);
    EXPECT_EQ(world.getLightCount(), 0U);

    const LightInstance3D light = world.addLight({.intensity = 3.0F});
    EXPECT_THROW(world.setLight(light, {.intensity = std::numeric_limits<float>::infinity()}), std::invalid_argument);
    EXPECT_FLOAT_EQ(world.getLight(light).intensity, 3.0F);
}

// A rectangle light keeps its width axis across its direction at a length of 1, and refuses a size that is not above 0, a width axis along its direction and shadows, which it does not cast.
TEST_F(RenderWorld3DTest, TurnsTheWidthOfARectangleLightAcrossItsDirection) {
    using Type = RenderWorld3D::LightType;
    const LightInstance3D panel = world.addLight({.type = Type::Rectangle, .direction = {0.0F, -2.0F, 0.0F}, .size = {2.0F, 0.5F}, .widthAxis = {3.0F, 4.0F, 0.0F}});
    const RenderWorld3D::LightOptions light = world.getLight(panel);
    EXPECT_NEAR(light.widthAxis.x, 1.0F, 1e-6F);
    EXPECT_NEAR(light.widthAxis.y, 0.0F, 1e-6F);
    EXPECT_NEAR(light.widthAxis.z, 0.0F, 1e-6F);
    EXPECT_FLOAT_EQ(light.size.x, 2.0F);

    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Rectangle, .size = {0.0F, 1.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Rectangle, .direction = {0.0F, -1.0F, 0.0F}, .widthAxis = {0.0F, 2.0F, 0.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Rectangle, .castsShadows = true})), std::invalid_argument);
    EXPECT_EQ(world.getLightCount(), 1U);
}

// The shadows of a light take from 1 to 4 cascades, a distance and biases that can serve, and a spot light that casts shadows stays below a right angle, which one shadow map covers.
TEST_F(RenderWorld3DTest, RefusesShadowsThatCannotDraw) {
    using Type = RenderWorld3D::LightType;
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowCascades = 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowCascades = 5})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowDistance = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowBias = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowNormalBias = std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Spot, .outerConeAngle = math::Math::kHalfPi, .castsShadows = true})), std::invalid_argument);
    EXPECT_NO_THROW(static_cast<void>(world.addLight({.type = Type::Spot, .outerConeAngle = math::Math::kHalfPi})));
    EXPECT_EQ(world.getLightCount(), 1U);

    // Every instance casts shadows until it asks otherwise.
    const MeshInstance3D crate = addAt(0.0F);
    EXPECT_TRUE(world.isCastingShadows(crate));
    world.setCastsShadows(crate, false);
    EXPECT_FALSE(world.isCastingShadows(crate));
    EXPECT_EQ(world.getInstances().castsShadows[0], 0);
}

} // namespace haylen::graphics3d
