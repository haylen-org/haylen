#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <optional>
#include <span>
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
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"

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

// An occluder keeps its rectangle as corners in the world, keeps its handle through removals and refuses a size without area.
TEST_F(RenderWorld3DTest, KeepsOccludersAsCornersInTheWorld) {
    const OccluderInstance3D first = world.addOccluder({.transform = math::Mat4::compose({0.0F, 1.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .size = {4.0F, 2.0F}});
    const OccluderInstance3D second = world.addOccluder({});
    ASSERT_EQ(world.getOccluderCount(), 2U);
    EXPECT_EQ(world.getOccluders()[0].corners[0], (math::Vec3{-2.0F, 0.0F, -2.0F}));
    EXPECT_EQ(world.getOccluders()[0].corners[2], (math::Vec3{2.0F, 2.0F, -2.0F}));

    world.removeOccluder(first);
    EXPECT_FALSE(world.containsOccluder(first));
    EXPECT_TRUE(world.containsOccluder(second));
    EXPECT_EQ(world.getOccluders()[0].corners[0], (math::Vec3{-0.5F, -0.5F, 0.0F}));

    world.setOccluder(second, {.size = {2.0F, 2.0F}, .layers = 4});
    EXPECT_EQ(world.getOccluder(second).layers, 4U);
    EXPECT_EQ(world.getOccluders()[0].layers, 4U);
    EXPECT_THROW(static_cast<void>(world.addOccluder({.size = {0.0F, 1.0F}})), std::invalid_argument);
    EXPECT_THROW(world.setOccluder(first, {}), std::invalid_argument);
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

// A transform or a tint that an instance already holds is no change, so a world whose values all come again in every frame lists only the instances that changed, and a teleport to the place an instance holds leaves the history of the views alone.
TEST_F(RenderWorld3DTest, TakesAValueThatAnInstanceHoldsAsNoChange) {
    const MeshInstance3D first = addAt(1.0F);
    const MeshInstance3D second = addAt(2.0F);
    world.clearChanged();
    const std::array instances{first, second};
    const std::array transforms{placedAt(1.0F), placedAt(3.0F)};
    world.setTransforms(instances, transforms);
    EXPECT_EQ(changedPlaces(), (std::vector<std::uint32_t>{1}));

    world.clearChanged();
    world.setTransform(first, placedAt(1.0F));
    world.setTint(first, math::Color::white());
    world.teleport(first, placedAt(1.0F));
    EXPECT_TRUE(world.getChanged().empty());
    EXPECT_EQ(world.getInstances().teleported[0], 0);

    world.setTint(second, kRed);
    world.teleport(first, placedAt(4.0F));
    EXPECT_EQ(changedPlaces(), (std::vector<std::uint32_t>{0, 1}));
    EXPECT_EQ(world.getInstances().teleported[0], 1);
}

// Seven floats of a position and a rotation place each instance with the scale of the last matrix it took, mirrored or flat on an axis alike, as the transforms of bodies and nodes come, and the same floats again change nothing.
TEST_F(RenderWorld3DTest, WritesPositionsAndRotationsAndKeepsTheScaleOfEachInstance) {
    const MeshInstance3D plain = addAt(0.0F);
    const MeshInstance3D large = world.add({.mesh = mesh, .materials = {material}, .transform = placedAt(0.0F, {2.0F, 2.0F, 2.0F})});
    const MeshInstance3D mirrored = world.add({.mesh = mesh, .materials = {material}, .transform = placedAt(0.0F, {-1.0F, 1.0F, 1.0F})});
    const MeshInstance3D flat = world.add({.mesh = mesh, .materials = {material}, .transform = placedAt(0.0F, {1.0F, 0.0F, 1.0F})});
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 2.0F);
    const std::array instances{plain, large, mirrored, flat};
    std::array<float, 28> values{};
    for (std::size_t index = 0; index < instances.size(); ++index) {
        const std::span<float> place = std::span(values).subspan(index * 7, 7);
        place[0] = static_cast<float>(index);
        place[3] = turn.x * 3.0F;
        place[4] = turn.y * 3.0F;
        place[5] = turn.z * 3.0F;
        place[6] = turn.w * 3.0F;
    }

    world.writeTransforms(instances, values, {});
    const math::Quat rotation = math::Quat{turn.x * 3.0F, turn.y * 3.0F, turn.z * 3.0F, turn.w * 3.0F}.getNormalized();
    EXPECT_EQ(world.getTransform(plain), math::Mat4::compose({0.0F, 0.0F, 0.0F}, rotation, {1.0F, 1.0F, 1.0F}));
    EXPECT_EQ(world.getTransform(large), math::Mat4::compose({1.0F, 0.0F, 0.0F}, rotation, {2.0F, 2.0F, 2.0F}));
    EXPECT_EQ(world.getTransform(mirrored), math::Mat4::compose({2.0F, 0.0F, 0.0F}, rotation, {-1.0F, 1.0F, 1.0F}));
    EXPECT_EQ(world.getTransform(flat), math::Mat4::compose({3.0F, 0.0F, 0.0F}, rotation, {1.0F, 0.0F, 1.0F}));

    world.clearChanged();
    for (int frame = 0; frame < 3; ++frame) {
        world.writeTransforms(instances, values, {});
    }
    EXPECT_TRUE(world.getChanged().empty());
}

// A world built in centimeters reaches a scene in meters through a scale that moves the positions and sizes the instances by the same factor, while the scale that each instance keeps stays its own.
TEST_F(RenderWorld3DTest, WritesTheTransformsOfAWorldAtAnotherScale) {
    const MeshInstance3D crate = world.add({.mesh = mesh, .materials = {material}, .transform = placedAt(0.0F, {2.0F, 1.0F, 1.0F})});
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 2.0F);
    const std::array instances{crate};
    const std::array values{300.0F, 50.0F, -100.0F, turn.x, turn.y, turn.z, turn.w};

    world.writeTransforms(instances, values, {.scale = 0.01F});
    EXPECT_EQ(world.getTransform(crate), math::Mat4::compose(math::Vec3{300.0F, 50.0F, -100.0F} * 0.01F, turn.getNormalized(), math::Vec3{2.0F, 1.0F, 1.0F} * 0.01F));
    world.writeTransforms(instances, values, {});
    EXPECT_EQ(world.getTransform(crate), math::Mat4::compose({300.0F, 50.0F, -100.0F}, turn.getNormalized(), {2.0F, 1.0F, 1.0F}));

    for (const float scale : {0.0F, -1.0F, std::numeric_limits<float>::infinity()}) {
        EXPECT_THROW(world.writeTransforms(instances, values, {.scale = scale}), std::invalid_argument);
    }
    EXPECT_EQ(world.getTransform(crate), math::Mat4::compose({300.0F, 50.0F, -100.0F}, turn.getNormalized(), {2.0F, 1.0F, 1.0F}));
}

// An instance placed by a matrix with a shear holds more than a position, a rotation and a scale, so seven floats refuse it instead of dropping the shear, and nothing moves when one handle or number is refused.
TEST_F(RenderWorld3DTest, WritesPositionsAndRotationsOrNoneOfThem) {
    const MeshInstance3D first = addAt(0.0F);
    math::Mat4 slanted = placedAt(0.0F);
    slanted.values[4] = 0.5F;
    const MeshInstance3D second = world.add({.mesh = mesh, .materials = {material}, .transform = slanted});
    std::array<float, 14> values{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 2.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    const std::array both{first, second};
    try {
        world.writeTransforms(both, values, {});
        ADD_FAILURE() << "A sheared instance took a position and a rotation.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "A mesh instance was placed by a matrix with a shear, which a position and a rotation cannot keep, so place it by its matrix instead.");
    }
    EXPECT_EQ(world.getTransform(first), placedAt(0.0F));

    world.setTransform(second, placedAt(5.0F, {1.0F, 3.0F, 1.0F}));
    world.writeTransforms(both, values, {});
    EXPECT_EQ(world.getTransform(second), math::Mat4::compose({2.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 3.0F, 1.0F}));

    values[0] = 9.0F;
    values[13] = 0.0F;
    EXPECT_THROW(world.writeTransforms(both, values, {}), std::invalid_argument);
    EXPECT_FLOAT_EQ(world.getTransform(first).getTranslation().x, 1.0F);
    EXPECT_THROW(world.writeTransforms(both, std::span(values).first(7), {}), std::invalid_argument);
    world.remove(first);
    values[13] = 1.0F;
    EXPECT_THROW(world.writeTransforms(both, values, {}), std::invalid_argument);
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

TEST_F(RenderWorld3DTest, RaycastFindsTheNearestInstanceThatItsOptionsReach) {
    MeshData3D data;
    data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    data.indices = {0, 1, 2};
    const Mesh3D pickable = Mesh3D::create(device, data, {.pickable = true});
    const MeshInstance3D far = world.add({.mesh = pickable, .materials = {material}, .transform = math::Mat4::compose({0.0F, 0.0F, -4.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    const MeshInstance3D near = world.add({.mesh = pickable, .materials = {material}, .transform = math::Mat4::compose({0.0F, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .layers = 2U});
    static_cast<void>(world.add({.mesh = mesh, .materials = {material}}));
    const math::Ray3D ray{{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}};

    const std::optional<RenderWorld3D::Hit> nearest = world.raycast(ray, {});
    ASSERT_TRUE(nearest.has_value());
    EXPECT_EQ(nearest->instance, near);
    EXPECT_NEAR(nearest->distance, 3.0F, 1e-5F);
    EXPECT_NEAR(nearest->point.z, -2.0F, 1e-5F);

    const std::optional<RenderWorld3D::Hit> firstLayer = world.raycast(ray, {.layers = 1U});
    ASSERT_TRUE(firstLayer.has_value());
    EXPECT_EQ(firstLayer->instance, far);

    world.setVisible(near, false);
    const std::optional<RenderWorld3D::Hit> visible = world.raycast(ray, {});
    ASSERT_TRUE(visible.has_value());
    EXPECT_EQ(visible->instance, far);
    const std::optional<RenderWorld3D::Hit> hidden = world.raycast(ray, {.hidden = true});
    ASSERT_TRUE(hidden.has_value());
    EXPECT_EQ(hidden->instance, near);
}

// A ray meets the copies of a batch in the space of their instance and tells which copy it met, and an empty batch meets nothing.
TEST_F(RenderWorld3DTest, RaycastMeetsEachCopyOfABatch) {
    MeshData3D data;
    data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    data.indices = {0, 1, 2};
    const Mesh3D pickable = Mesh3D::create(device, data, {.pickable = true});
    const MeshInstance3D batch = world.add({.mesh = pickable, .materials = {material}, .transform = math::Mat4::compose({3.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    const std::vector<math::Mat4> copies{math::Mat4::compose({-3.0F, 0.0F, -5.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), math::Mat4::compose({-3.0F, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), math::Mat4::compose({2.0F, 0.0F, -1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
    world.setBatch(batch, copies);
    const math::Ray3D ray{{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}};

    const std::optional<RenderWorld3D::Hit> hit = world.raycast(ray, {});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->instance, batch);
    EXPECT_EQ(hit->copy, 1U);
    EXPECT_NEAR(hit->point.z, -2.0F, 1e-5F);
    EXPECT_NEAR(hit->distance, 3.0F, 1e-5F);

    world.setBatch(batch, std::span<const math::Mat4>{});
    EXPECT_FALSE(world.raycast(ray, {}).has_value());
}

TEST_F(RenderWorld3DTest, RefusesDrawDistancesOutOfOrderAndBiasesAtOrBelowZero) {
    const MeshInstance3D instance = addAt(0.0F);

    world.setDrawDistance(instance, 1.0F, 50.0F);
    EXPECT_EQ(world.getDrawDistance(instance), (math::Vec2{1.0F, 50.0F}));
    EXPECT_THROW(world.setDrawDistance(instance, 5.0F, 1.0F), std::invalid_argument);
    EXPECT_THROW(world.setLodBias(instance, 0.0F), std::invalid_argument);
    world.setLodBias(instance, 2.0F);
    EXPECT_FLOAT_EQ(world.getLodBias(instance), 2.0F);
}

// The bounds of a batched instance hold every copy, placed in the space of the instance, and each change of the copies grows the revision of the batch.
TEST_F(RenderWorld3DTest, BoundsEveryCopyOfABatchAndCountsItsChanges) {
    const MeshInstance3D instance = addAt(10.0F);
    const std::vector<math::Mat4> copies{placedAt(-5.0F), placedAt(5.0F)};
    world.setBatch(instance, copies);
    ASSERT_TRUE(world.isBatched(instance));

    const math::Sphere& bounds = world.getBounds(instance);
    EXPECT_NEAR(bounds.center.x, 10.0F, 1e-4F);
    EXPECT_GE(bounds.radius, 6.0F);
    const std::uint32_t revision = world.getBatch(instance).revision;

    const std::vector<float> floats(16 * 3, 0.0F);
    std::vector<float> placed = floats;
    for (std::size_t copy = 0; copy < 3; ++copy) {
        placed[copy * 16] = 1.0F;
        placed[copy * 16 + 5] = 1.0F;
        placed[copy * 16 + 10] = 1.0F;
        placed[copy * 16 + 15] = 1.0F;
    }

    world.setBatch(instance, std::span<const float>(placed));
    EXPECT_EQ(world.getBatch(instance).transforms.size(), 3U);
    EXPECT_GT(world.getBatch(instance).revision, revision);

    world.clearBatch(instance);
    EXPECT_FALSE(world.isBatched(instance));
    EXPECT_NEAR(world.getBounds(instance).center.x, 10.0F, 1e-4F);
}

TEST_F(RenderWorld3DTest, RefusesABatchWhoseTintsOrNumbersDoNotFit) {
    const MeshInstance3D instance = addAt(0.0F);
    const std::vector<math::Mat4> copies{placedAt(0.0F), placedAt(1.0F)};
    const std::vector<math::Color> tints{kRed};
    EXPECT_THROW(world.setBatch(instance, copies, tints), std::invalid_argument);

    const std::vector<float> partial(20, 0.0F);
    EXPECT_THROW(world.setBatch(instance, std::span<const float>(partial)), std::invalid_argument);

    std::vector<float> broken(16, 0.0F);
    broken[3] = std::numeric_limits<float>::infinity();
    EXPECT_THROW(world.setBatch(instance, std::span<const float>(broken)), std::invalid_argument);
}

// The time of the world moves by the time of each frame times its scale, and a scale of 0 holds it still.
TEST_F(RenderWorld3DTest, MovesItsTimeByItsScale) {
    world.setTime(10.0);
    world.setTimeScale(0.5F);
    world.advanceTime(2.0);
    EXPECT_DOUBLE_EQ(world.getTime(), 11.0);
    world.setTimeScale(0.0F);
    world.advanceTime(2.0);
    EXPECT_DOUBLE_EQ(world.getTime(), 11.0);
    EXPECT_THROW(world.setTimeScale(-1.0F), std::invalid_argument);
    EXPECT_THROW(world.setTime(std::numeric_limits<double>::quiet_NaN()), std::invalid_argument);
}

} // namespace haylen::graphics3d
