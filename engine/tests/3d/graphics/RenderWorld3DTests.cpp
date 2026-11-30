#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

// Keeps mesh instances in a render world: handles that outlive removals, contiguous arrays, the spheres that culling reads and the list of what changed for the renderer.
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

    graphics::Device device{std::make_unique<gpu::NullDevice>()};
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

} // namespace haylen::graphics3d
