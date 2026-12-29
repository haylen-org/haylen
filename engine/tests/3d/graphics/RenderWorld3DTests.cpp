#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/FogVolumeInstance3D.hpp"
#include "haylen/3d/graphics/LightProbeGridInstance3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/OccluderMesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/ReflectionProbeInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/WrittenCopies3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::graphics3d {

// Keeps mesh instances and lights in a render world: handles that outlive removals, contiguous arrays, the spheres that culling reads, the list of what changed for the renderer, the palettes and morph weights of deformed instances and the checks of lights.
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

    // The triangle of the world, whose two lower vertices follow joint 0 and whose top vertex follows joint 1 when the options ask for a skin, and whose top vertex a morph target lifts by one meter when they ask for one, which rays meet.
    [[nodiscard]] Mesh3D makeDeformed(bool skin, bool morph) {
        MeshData3D data;
        data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
        data.indices = {0, 1, 2};
        if (skin) {
            data.joints = {{0, 0, 0, 0}, {0, 0, 0, 0}, {1, 0, 0, 0}};
            data.weights.assign(3, {1.0F, 0.0F, 0.0F, 0.0F});
        }

        if (morph) {
            data.morphTargets = {{.name = "lift", .positions = {{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}}};
        }

        return Mesh3D::create(device, data, {.pickable = true});
    }

    [[nodiscard]] static math::Mat4 movedBy(math::Vec3 offset) {
        return math::Mat4::compose(offset, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    }

    [[nodiscard]] std::vector<std::uint32_t> deformedPlaces() const {
        std::vector<std::uint32_t> places(world.getDeformed().begin(), world.getDeformed().end());
        std::ranges::sort(places);
        return places;
    }

    [[nodiscard]] std::vector<std::uint32_t> changedPlaces() const {
        std::vector<std::uint32_t> places(world.getChanged().begin(), world.getChanged().end());
        std::ranges::sort(places);
        return places;
    }

    // A part that shows one instance, places it once and counts its calls.
    class Beacon final : public RenderWorld3D::Part {
      public:
        Beacon(Mesh3D shownMesh, Material3D shownMaterial) : mesh(std::move(shownMesh)), material(std::move(shownMaterial)) {}

        void prepare(RenderWorld3D& shownWorld) override {
            ++prepared;
            if (!instance) {
                instance = shownWorld.add({.mesh = mesh, .materials = {material}});
            }
        }

        [[nodiscard]] bool owns(MeshInstance3D value) const noexcept override {
            return instance == value;
        }

        void shiftOrigin(const math::DVec3& offset) override {
            shifted += offset;
        }

        void leave(RenderWorld3D& shownWorld) noexcept override {
            if (instance) {
                shownWorld.remove(*std::exchange(instance, std::nullopt));
            }
        }

        Mesh3D mesh;
        Material3D material;
        std::optional<MeshInstance3D> instance;
        math::DVec3 shifted{};
        int prepared = 0;
    };

    // A part with one pickable instance that takes the presses of the pointers it hears unless it is told to leave them, and records every event with whether its ray met the part.
    class Listener final : public RenderWorld3D::Part {
      public:
        struct Heard {
            ui::PointerEvent::Kind kind = ui::PointerEvent::Kind::Move;
            bool met = false;

            friend bool operator==(const Heard&, const Heard&) = default;
        };

        Listener(Mesh3D shownMesh, Material3D shownMaterial) : mesh(std::move(shownMesh)), material(std::move(shownMaterial)) {}

        void prepare(RenderWorld3D& shownWorld) override {
            if (!instance) {
                instance = shownWorld.add({.mesh = mesh, .materials = {material}});
            }
        }

        void leave(RenderWorld3D& shownWorld) noexcept override {
            shownWorld.remove(*std::exchange(instance, std::nullopt));
        }

        [[nodiscard]] bool takesPointers(MeshInstance3D value) const noexcept override {
            return instance == value;
        }

        bool handlePointer(const ui::PointerEvent& event, const math::Ray3D&, const RenderWorld3D::Hit* hit) override {
            heard.push_back({event.kind, hit != nullptr});
            return takes;
        }

        Mesh3D mesh;
        Material3D material;
        std::optional<MeshInstance3D> instance;
        std::vector<Heard> heard;
        bool takes = true;
    };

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

// An occluder keeps the place of its shape in the world, the rectangle of its size or its mesh, keeps its handle through removals and refuses a size without area.
TEST_F(RenderWorld3DTest, KeepsOccludersWhereTheyLieInTheWorld) {
    const OccluderInstance3D first = world.addOccluder({.transform = math::Mat4::compose({0.0F, 1.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .size = {4.0F, 2.0F}});
    const OccluderInstance3D second = world.addOccluder({});
    ASSERT_EQ(world.getOccluderCount(), 2U);
    EXPECT_EQ(world.getOccluders()[0].mesh, OccluderMesh3D::getSquare());
    EXPECT_EQ(world.getOccluders()[0].transform.apply({0.5F, 0.5F, 0.0F}), (math::Vec3{2.0F, 2.0F, -2.0F}));
    EXPECT_EQ(world.getOccluders()[0].bounds.center, (math::Vec3{0.0F, 1.0F, -2.0F}));
    EXPECT_GE(world.getOccluders()[0].bounds.radius, std::sqrt(5.0F) - 1e-5F);

    world.removeOccluder(first);
    EXPECT_FALSE(world.containsOccluder(first));
    EXPECT_TRUE(world.containsOccluder(second));
    EXPECT_EQ(world.getOccluders()[0].bounds.center, (math::Vec3{}));

    world.setOccluder(second, {.size = {2.0F, 2.0F}, .layers = 4});
    EXPECT_EQ(world.getOccluder(second).layers, 4U);
    EXPECT_EQ(world.getOccluders()[0].layers, 4U);

    const std::shared_ptr<const OccluderMesh3D> block = OccluderMesh3D::create(Primitives3D::box({}));
    world.setOccluder(second, {.size = {2.0F, 2.0F}, .mesh = block});
    EXPECT_EQ(world.getOccluders()[0].mesh, block);
    EXPECT_EQ(world.getOccluders()[0].transform, math::Mat4::identity());
    EXPECT_THROW(static_cast<void>(world.addOccluder({.size = {0.0F, 1.0F}})), std::invalid_argument);
    EXPECT_THROW(world.setOccluder(first, {}), std::invalid_argument);
}

// Everything that the world holds stays where it is as its origin moves, and floats handed over again place an instance anew, since they name another place now.
TEST_F(RenderWorld3DTest, KeepsWhatItHoldsInPlaceAsItsOriginMoves) {
    const std::array<float, RenderWorld3D::kTransformFloats> floats{4100.0F, 2.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    const std::array instances{addAt(0.0F)};
    world.writeTransforms(instances, floats, {});
    const LightInstance3D lamp = world.addLight({.type = lighting3d::Light3D::Type::Point, .position = {4097.0F, 3.0F, 0.0F}, .shadowPlane = {.normal = {1.0F, 0.0F, 0.0F}, .distance = 4090.0F}});
    const DecalInstance3D stain = world.addDecal({.position = {4098.0F, 0.0F, 0.0F}});
    const ReflectionProbeInstance3D hall = world.addReflectionProbe({.position = {4102.0F, 0.0F, 0.0F}});
    const OccluderInstance3D wall = world.addOccluder({.transform = placedAt(4099.0F)});
    const LodGroup3D house = world.addLodGroup({.screenSizes = {0.2F}, .bounds = math::Sphere3D{{4101.0F, 0.0F, 0.0F}, 5.0F}});
    const ClipGroup3D section = world.addClipGroup({.planes = {{.normal = {1.0F, 0.0F, 0.0F}, .distance = 4090.0F}}});
    const auto beacon = std::make_shared<Beacon>(mesh, material);
    world.addPart(beacon);
    const MeshInstance3D sparks = addAt(0.0F);
    const graphics::Buffer records = device.createBuffer(WrittenCopies3D::kRecordSize, {.usage = {.vertex = true, .storage = true}, .update = gpu::Device::BufferUpdate::Dynamic});
    world.setBatch(sparks, WrittenCopies3D{.records = records, .count = 1, .bounds = {{4100.0F, 0.0F, 0.0F}, {4104.0F, 0.0F, 0.0F}}});
    const std::uint64_t lightsVersion = world.getLightsVersion();
    world.clearChanged();

    world.setOrigin({4096.0, 0.0, 0.0});
    EXPECT_EQ(world.getOrigin(), (math::DVec3{4096.0, 0.0, 0.0}));
    EXPECT_EQ(world.getTransform(instances[0]).getTranslation(), (math::Vec3{4.0F, 2.0F, 0.0F}));
    EXPECT_NEAR(world.getBounds(instances[0]).center.x, 4.0F, 1e-3F);
    EXPECT_EQ(world.getBounds(sparks).center, (math::Vec3{6.0F, 0.0F, 0.0F}));
    EXPECT_EQ(world.getChanged().size(), 2U);
    EXPECT_EQ(world.getLight(lamp).position, (math::Vec3{1.0F, 3.0F, 0.0F}));
    EXPECT_FLOAT_EQ(world.getLight(lamp).shadowPlane.distance, -6.0F);
    EXPECT_NE(world.getLightsVersion(), lightsVersion);
    EXPECT_EQ(world.getDecal(stain).position, (math::Vec3{2.0F, 0.0F, 0.0F}));
    EXPECT_EQ(world.getReflectionProbe(hall).position, (math::Vec3{6.0F, 0.0F, 0.0F}));
    EXPECT_EQ(world.getOccluder(wall).transform, placedAt(3.0F));
    EXPECT_EQ(world.getOccluders()[0].bounds.center, (math::Vec3{3.0F, 0.0F, 0.0F}));
    EXPECT_EQ(world.getLodGroupBounds(house).center, (math::Vec3{5.0F, 0.0F, 0.0F}));
    EXPECT_FLOAT_EQ(world.getClipGroup(section).planes[0].distance, -6.0F);
    EXPECT_EQ(beacon->shifted, (math::DVec3{4096.0, 0.0, 0.0}));

    world.writeTransforms(instances, floats, {});
    EXPECT_EQ(world.getTransform(instances[0]).getTranslation(), (math::Vec3{4100.0F, 2.0F, 0.0F}));
    EXPECT_THROW(world.setOrigin({std::numeric_limits<double>::infinity(), 0.0, 0.0}), std::invalid_argument);
}

TEST_F(RenderWorld3DTest, PlacesTheSphereOfTheMeshByTheTransform) {
    const MeshInstance3D instance = addAt(2.0F);
    const math::Sphere3D local = mesh.getSphere();

    world.setTransform(instance, placedAt(2.0F, {1.0F, 3.0F, 1.0F}));
    const math::Sphere3D& placed = world.getBounds(instance);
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

// What keeps a picture of the world, such as the scene of the rays, draws again only what the world lists, and a mesh keeps no record of the instances that show it.
TEST_F(RenderWorld3DTest, ListsAnInstanceThatTakesAnotherMesh) {
    const MeshInstance3D crate = addAt(1.0F);
    static_cast<void>(addAt(2.0F));
    world.clearChanged();
    world.setMesh(crate, mesh);
    EXPECT_FALSE(world.hasChanged());

    world.setMesh(crate, makeDeformed(false, false));
    EXPECT_TRUE(std::ranges::equal(world.getReshown(), std::array<std::uint32_t, 1>{0}));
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

// The same seven floats again leave an instance as it is, unless a matrix placed it since, which the next placement replaces even with the floats it had before, while an instance that a removal moved keeps the floats of its own.
TEST_F(RenderWorld3DTest, PlacesAgainTheInstancesThatAMatrixMovedSinceTheirLastFloats) {
    const MeshInstance3D gone = addAt(0.0F);
    const MeshInstance3D crate = addAt(0.0F);
    const std::array values{1.0F, 2.0F, 3.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    const std::array instances{crate};
    world.writeTransforms(instances, values, {});

    world.setTransform(crate, placedAt(9.0F));
    world.writeTransforms(instances, values, {});
    EXPECT_EQ(world.getTransform(crate), math::Mat4::compose({1.0F, 2.0F, 3.0F}, math::Quat{}, {1.0F, 1.0F, 1.0F}));

    world.teleport(crate, placedAt(7.0F));
    world.remove(gone);
    world.writeTransforms(instances, values, {});
    EXPECT_EQ(world.getTransform(crate), math::Mat4::compose({1.0F, 2.0F, 3.0F}, math::Quat{}, {1.0F, 1.0F, 1.0F}));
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
    const LightInstance3D lamp = world.addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 800.0F, .position = {1.0F, 2.0F, 3.0F}});
    EXPECT_FLOAT_EQ(world.getLight(sun).direction.y, -0.6F);
    EXPECT_FLOAT_EQ(world.getLight(sun).direction.z, 0.8F);

    world.removeLight(sun);
    EXPECT_FALSE(world.containsLight(sun));
    ASSERT_EQ(world.getLightCount(), 1U);
    EXPECT_FLOAT_EQ(world.getLights()[0].intensity, 800.0F);

    lighting3d::Light3D moved = world.getLight(lamp);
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

// A decal keeps its handle and its turn while others leave, and its rotation at a length of 1.
TEST_F(RenderWorld3DTest, KeepsDecalsWithStableHandlesAndTheirTurns) {
    const DecalInstance3D hole = world.addDecal({.rotation = {0.0F, 0.0F, 0.0F, 2.0F}});
    const DecalInstance3D stain = world.addDecal({.position = {1.0F, 0.0F, 0.0F}, .order = 3});
    const DecalInstance3D poster = world.addDecal({.position = {2.0F, 0.0F, 0.0F}});
    EXPECT_EQ(world.getDecal(hole).rotation, math::Quat::identity());
    ASSERT_EQ(world.getDecalCount(), 3U);
    const std::uint64_t turn = world.getDecals()[2].turn;

    world.removeDecal(hole);
    EXPECT_FALSE(world.containsDecal(hole));
    ASSERT_EQ(world.getDecalCount(), 2U);
    EXPECT_EQ(world.getDecals()[0].turn, turn);
    EXPECT_FLOAT_EQ(world.getDecal(poster).position.x, 2.0F);

    RenderWorld3D::DecalOptions moved = world.getDecal(poster);
    moved.position = {4.0F, 0.0F, 0.0F};
    world.setDecal(poster, moved);
    EXPECT_FLOAT_EQ(world.getDecals()[0].options.position.x, 4.0F);
    EXPECT_EQ(world.getDecals()[0].turn, turn);
    EXPECT_EQ(world.getDecal(stain).order, 3);

    // The slot of the removed decal serves the next one under a new generation, so the old handle names nothing.
    const DecalInstance3D next = world.addDecal({});
    EXPECT_EQ(next.slot, hole.slot);
    EXPECT_NE(next, hole);
    EXPECT_THROW(static_cast<void>(world.getDecal(hole)), std::invalid_argument);
    EXPECT_THROW(world.setDecal(hole, {}), std::invalid_argument);
    world.removeDecal(hole);
    EXPECT_EQ(world.getDecalCount(), 3U);
}

// A refused decal leaves the world as it was, and a refused change keeps the decal as it was.
TEST_F(RenderWorld3DTest, RefusesDecalsThatCannotShow) {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    const graphics::Device::TextureData sheet{.type = gpu::Device::TextureType::Array, .width = 4, .height = 4, .layers = 2};
    const std::array<RenderWorld3D::DecalOptions, 19> refused{{
        {.position = {kNan, 0.0F, 0.0F}}, {.rotation = {0.0F, 0.0F, 0.0F, 0.0F}}, {.size = {1.0F, 0.0F, 1.0F}}, {.size = {1.0F, 1.0F, kInfinity}}, {.color = {.r = -1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}}, {.color = {.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 1.5F}}, {.normalScale = kNan}, {.metallic = 1.5F}, {.roughness = -0.5F}, {.emissiveColor = {.r = kNan, .g = 0.0F, .b = 0.0F, .a = 1.0F}}, {.emissiveStrength = -1.0F}, {.region = {0.0F, 0.0F, 0.0F, 1.0F}}, {.region = {kNan, 0.0F, 1.0F, 1.0F}}, {.maxAngle = 0.0F}, {.maxAngle = 4.0F}, {.maxAngle = 0.5F, .fadeAngle = 1.0F}, {.maxDistance = 0.0F}, {.fadeDistance = kInfinity}, {.baseColorTexture = device.createTexture(sheet, math::Color::white())},
    }};
    for (std::size_t index = 0; index < refused.size(); ++index) {
        EXPECT_THROW(static_cast<void>(world.addDecal(refused[index])), std::invalid_argument) << index;
    }

    EXPECT_EQ(world.getDecalCount(), 0U);
    const DecalInstance3D decal = world.addDecal({.order = 2});
    EXPECT_THROW(world.setDecal(decal, {.size = {-1.0F, 1.0F, 1.0F}}), std::invalid_argument);
    EXPECT_EQ(world.getDecal(decal).order, 2);
}

// A reflection probe keeps its handle while others leave, takes a refused change without losing its options, and its old handle never names the probe that takes its slot.
TEST_F(RenderWorld3DTest, KeepsReflectionProbesWithStableHandles) {
    const ReflectionProbeInstance3D hall = world.addReflectionProbe({.rotation = {0.0F, 0.0F, 0.0F, 2.0F}});
    const ReflectionProbeInstance3D garage = world.addReflectionProbe({.priority = 3});
    EXPECT_EQ(world.getReflectionProbe(hall).rotation, math::Quat::identity());
    world.removeReflectionProbe(hall);
    ASSERT_EQ(world.getReflectionProbeCount(), 1U);
    EXPECT_FALSE(world.containsReflectionProbe(hall));

    EXPECT_THROW(world.setReflectionProbe(garage, {.resolution = 1024}), std::invalid_argument);
    EXPECT_EQ(world.getReflectionProbe(garage).priority, 3);
    world.refreshReflectionProbe(garage);
    EXPECT_EQ(world.getReflectionProbes()[0].refreshes, 1U);

    const ReflectionProbeInstance3D next = world.addReflectionProbe({});
    EXPECT_NE(next, hall);
    EXPECT_THROW(static_cast<void>(world.getReflectionProbe(hall)), std::invalid_argument);
    EXPECT_THROW(world.refreshReflectionProbe(hall), std::invalid_argument);
}

TEST_F(RenderWorld3DTest, RefusesReflectionProbesThatCannotCapture) {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    const std::array<lighting3d::ReflectionProbe3D, 16> refused{{
        {.position = {kNan, 0.0F, 0.0F}},
        {.rotation = {0.0F, 0.0F, 0.0F, 0.0F}},
        {.size = {1.0F, 0.0F, 1.0F}},
        {.size = {1.0F, 1.0F, kInfinity}},
        {.captureOffset = {0.0F, kNan, 0.0F}},
        {.blendDistance = -1.0F},
        {.intensity = kNan},
        {.resolution = 8},
        {.resolution = 100},
        {.updateInterval = -0.5F},
        {.facesPerFrame = 0},
        {.facesPerFrame = 7},
        {.nearPlane = 0.0F},
        {.nearPlane = 5.0F, .farPlane = 5.0F},
        {.farPlane = kInfinity},
        {.clearColor = {.r = kNan, .g = 0.0F, .b = 0.0F, .a = 1.0F}},
    }};
    for (std::size_t index = 0; index < refused.size(); ++index) {
        EXPECT_THROW(static_cast<void>(world.addReflectionProbe(refused[index])), std::invalid_argument) << index;
    }

    EXPECT_EQ(world.getReflectionProbeCount(), 0U);
}

// A volume of fog keeps its handle while others leave, its old handle never names the volume that takes its slot, options that it already holds keep the version of the volumes, and it stays in place as the origin of the world moves.
TEST_F(RenderWorld3DTest, KeepsFogVolumesWithStableHandles) {
    const FogVolumeInstance3D smoke = world.addFogVolume({.rotation = {0.0F, 0.0F, 0.0F, 2.0F}});
    const FogVolumeInstance3D steam = world.addFogVolume({.position = {5.0F, 0.0F, 0.0F}, .density = 0.4F});
    EXPECT_EQ(world.getFogVolume(smoke).rotation, math::Quat::identity());
    world.removeFogVolume(smoke);
    ASSERT_EQ(world.getFogVolumeCount(), 1U);
    EXPECT_FALSE(world.containsFogVolume(smoke));
    EXPECT_FLOAT_EQ(world.getFogVolume(steam).density, 0.4F);

    const std::uint64_t version = world.getFogVolumesVersion();
    world.setFogVolume(steam, world.getFogVolume(steam));
    EXPECT_EQ(world.getFogVolumesVersion(), version);
    world.setFogVolume(steam, {.position = {5.0F, 0.0F, 0.0F}, .density = 0.6F});
    EXPECT_GT(world.getFogVolumesVersion(), version);
    world.setOrigin({4.0, 0.0, 0.0});
    EXPECT_EQ(world.getFogVolume(steam).position, (math::Vec3{1.0F, 0.0F, 0.0F}));

    const FogVolumeInstance3D next = world.addFogVolume({});
    EXPECT_NE(next, smoke);
    EXPECT_THROW(world.setFogVolume(smoke, {}), std::invalid_argument);
}

TEST_F(RenderWorld3DTest, RefusesFogVolumesWithValuesOutOfTheirRange) {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    const std::array<lighting3d::FogVolume3D, 13> refused{{
        {.position = {kNan, 0.0F, 0.0F}},
        {.rotation = {0.0F, 0.0F, 0.0F, 0.0F}},
        {.size = {1.0F, 0.0F, 1.0F}},
        {.density = -0.1F},
        {.fadeDistance = -1.0F},
        {.color = {.r = kNan, .g = 0.0F, .b = 0.0F, .a = 1.0F}},
        {.intensity = -1.0F},
        {.environment = 1.5F},
        {.scattering = 1.5F},
        {.tint = {.r = 0.0F, .g = kNan, .b = 0.0F, .a = 1.0F}},
        {.anisotropy = 1.0F},
        {.noise = 1.5F},
        {.noiseSize = 0.0F},
    }};
    for (std::size_t index = 0; index < refused.size(); ++index) {
        EXPECT_THROW(static_cast<void>(world.addFogVolume(refused[index])), std::invalid_argument) << index;
    }

    EXPECT_EQ(world.getFogVolumeCount(), 0U);
}

// A grid of light probes keeps its handle while others leave, takes a refused change without losing its options, and its old handle never names the grid that takes its slot.
TEST_F(RenderWorld3DTest, KeepsLightProbeGridsWithStableHandles) {
    const LightProbeGridInstance3D hall = world.addLightProbeGrid({.rotation = {0.0F, 0.0F, 0.0F, 2.0F}});
    const LightProbeGridInstance3D garage = world.addLightProbeGrid({.priority = 3});
    EXPECT_EQ(world.getLightProbeGrid(hall).rotation, math::Quat::identity());
    world.removeLightProbeGrid(hall);
    ASSERT_EQ(world.getLightProbeGridCount(), 1U);
    EXPECT_FALSE(world.containsLightProbeGrid(hall));

    EXPECT_THROW(world.setLightProbeGrid(garage, {.resolution = 128}), std::invalid_argument);
    EXPECT_EQ(world.getLightProbeGrid(garage).priority, 3);
    world.refreshLightProbeGrid(garage);
    EXPECT_EQ(world.getLightProbeGrids()[0].refreshes, 1U);

    const LightProbeGridInstance3D next = world.addLightProbeGrid({});
    EXPECT_NE(next, hall);
    EXPECT_THROW(world.refreshLightProbeGrid(hall), std::invalid_argument);
}

TEST_F(RenderWorld3DTest, RefusesLightProbeGridsThatCannotCapture) {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    const std::array<lighting3d::LightProbeGrid3D, 15> refused{{
        {.position = {kNan, 0.0F, 0.0F}},
        {.rotation = {0.0F, 0.0F, 0.0F, 0.0F}},
        {.size = {1.0F, 0.0F, 1.0F}},
        {.counts = {1, 2, 2}},
        {.counts = {64, 64, 64}},
        {.blendDistance = -1.0F},
        {.normalBias = kNan},
        {.intensity = -1.0F},
        {.resolution = 48},
        {.updateInterval = -0.5F},
        {.probesPerFrame = 9},
        {.bounces = 0},
        {.raysPerProbe = 8},
        {.hysteresis = 1.0F},
        {.nearPlane = 5.0F, .farPlane = 5.0F},
    }};
    for (std::size_t index = 0; index < refused.size(); ++index) {
        EXPECT_THROW(static_cast<void>(world.addLightProbeGrid(refused[index])), std::invalid_argument) << index;
    }

    EXPECT_EQ(world.getLightProbeGridCount(), 0U);
}

// Options that a light already holds, such as the place of a lamp that follows a still object in every frame, keep the version of the lights, so a view of the world holds still.
TEST_F(RenderWorld3DTest, KeepsTheVersionOfItsLightsForOptionsThatALightHolds) {
    const LightInstance3D lamp = world.addLight({.type = lighting3d::Light3D::Type::Point, .position = {1.0F, 2.0F, 3.0F}});
    const LightInstance3D sun = world.addLight({.direction = {0.0F, -3.0F, 4.0F}});
    const std::uint64_t version = world.getLightsVersion();
    world.setLight(lamp, world.getLight(lamp));
    world.setLight(sun, {.direction = {0.0F, -3.0F, 4.0F}});
    EXPECT_EQ(world.getLightsVersion(), version);

    lighting3d::Light3D moved = world.getLight(lamp);
    moved.position = {1.0F, 2.5F, 3.0F};
    world.setLight(lamp, moved);
    EXPECT_GT(world.getLightsVersion(), version);
}

// A refused light leaves the world as it was, and a refused change keeps the light as it was.
TEST_F(RenderWorld3DTest, RefusesLightsThatCannotShine) {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(static_cast<void>(world.addLight({.intensity = kNan})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.temperature = 500.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.intensityUnit = lighting3d::Light3D::IntensityUnit::Lumens})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.specular = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.maxDistance = 0.0F})), std::invalid_argument);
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
    using Type = lighting3d::Light3D::Type;
    const LightInstance3D panel = world.addLight({.type = Type::Rectangle, .direction = {0.0F, -2.0F, 0.0F}, .size = {2.0F, 0.5F}, .widthAxis = {3.0F, 4.0F, 0.0F}});
    const lighting3d::Light3D light = world.getLight(panel);
    EXPECT_NEAR(light.widthAxis.x, 1.0F, 1e-6F);
    EXPECT_NEAR(light.widthAxis.y, 0.0F, 1e-6F);
    EXPECT_NEAR(light.widthAxis.z, 0.0F, 1e-6F);
    EXPECT_FLOAT_EQ(light.size.x, 2.0F);

    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Rectangle, .size = {0.0F, 1.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Rectangle, .direction = {0.0F, -1.0F, 0.0F}, .widthAxis = {0.0F, 2.0F, 0.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Rectangle, .castsShadows = true})), std::invalid_argument);
    EXPECT_EQ(world.getLightCount(), 1U);
}

// A point light shines by a profile with its width axis across its direction, the world keeps each profile once while a light shines by it, a light that changes its profile gives the old one back first, and the world refuses a profile on another type of light and past its profiles.
TEST_F(RenderWorld3DTest, KeepsTheProfilesThatItsPointLightsShineBy) {
    using Type = lighting3d::Light3D::Type;
    std::vector<lighting3d::LightProfile3D> profiles;
    for (std::size_t index = 0; index <= RenderWorld3D::kMaxLightProfiles; ++index) {
        const std::string text = "IESNA:LM-63-2002\nTILT=NONE\n1 1000 1 2 1 1 2 0 0 0\n1 1 100\n0 180\n0\n" + std::to_string(index + 1) + " 0\n";
        profiles.push_back(lighting3d::LightProfile3D::fromIes(text, "lamps/" + std::to_string(index) + ".ies"));
    }

    const LightInstance3D lamp = world.addLight({.type = Type::Point, .direction = {0.0F, -1.0F, 0.0F}, .widthAxis = {2.0F, 3.0F, 0.0F}, .profile = profiles[0]});
    const LightInstance3D twin = world.addLight({.type = Type::Point, .profile = profiles[0]});
    EXPECT_NEAR(world.getLight(lamp).widthAxis.x, 1.0F, 1e-6F);
    EXPECT_NEAR(world.getLight(lamp).widthAxis.y, 0.0F, 1e-6F);
    ASSERT_EQ(world.getLightProfiles().size(), 1U);
    EXPECT_EQ(world.findLightProfile(profiles[0]), 0U);

    for (std::size_t index = 1; index < RenderWorld3D::kMaxLightProfiles; ++index) {
        static_cast<void>(world.addLight({.type = Type::Point, .profile = profiles[index]}));
    }

    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Point, .profile = profiles.back()})), std::invalid_argument);
    lighting3d::Light3D changed = world.getLight(twin);
    changed.profile = profiles.back();
    EXPECT_THROW(world.setLight(twin, changed), std::invalid_argument);
    EXPECT_EQ(world.getLight(twin).profile, profiles[0]);
    world.removeLight(lamp);
    world.setLight(twin, changed);
    EXPECT_FALSE(world.findLightProfile(profiles[0]).has_value());
    EXPECT_TRUE(world.findLightProfile(profiles.back()).has_value());
    EXPECT_EQ(world.getLightProfiles().size(), RenderWorld3D::kMaxLightProfiles);

    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Spot, .profile = profiles[1]})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Point, .widthAxis = {0.0F, -2.0F, 0.0F}, .profile = profiles[1]})), std::invalid_argument);
}

// The shadows of a light take maps of a power of 2 of texels on a side, from 1 to 4 cascades, a distance and biases that can serve, a source and a blur within their ranges, and a spot light that casts shadows stays below a right angle, which one shadow map covers.
TEST_F(RenderWorld3DTest, RefusesShadowsThatCannotDraw) {
    using Type = lighting3d::Light3D::Type;
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowMapSize = 1000})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowMapSize = 4096})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowCascades = 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowCascades = 5})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowDistance = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowBias = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowNormalBias = std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.type = Type::Spot, .outerConeAngle = math::Math::kHalfPi, .castsShadows = true})), std::invalid_argument);
    EXPECT_NO_THROW(static_cast<void>(world.addLight({.type = Type::Spot, .outerConeAngle = math::Math::kHalfPi})));
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .sourceRadius = -0.1F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .sourceAngle = 1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowBlur = 9.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowBlur = std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowIntensity = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowCascadeSplit = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowCascadeBlend = -0.1F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowDistanceFade = std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowLeakReduction = 4.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowIntensity = std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowMethod = lighting3d::Light3D::ShadowMethod::Planar, .shadowPlane = {.normal = {0.0F, 0.0F, 0.0F}, .distance = 1.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addLight({.castsShadows = true, .shadowMethod = lighting3d::Light3D::ShadowMethod::Planar, .shadowPlane = {.normal = {0.0F, 1.0F, 0.0F}, .distance = std::numeric_limits<float>::infinity()}})), std::invalid_argument);
    EXPECT_EQ(world.getLightCount(), 1U);

    // The shadow plane keeps a normal of length 1, which scales its distance with it.
    const LightInstance3D floor = world.addLight({.type = Type::Spot, .castsShadows = true, .shadowMethod = lighting3d::Light3D::ShadowMethod::Planar, .shadowPlane = {.normal = {0.0F, 2.0F, 0.0F}, .distance = -1.0F}});
    EXPECT_FLOAT_EQ(world.getLight(floor).shadowPlane.normal.y, 1.0F);
    EXPECT_FLOAT_EQ(world.getLight(floor).shadowPlane.distance, -0.5F);

    // Every instance casts shadows until it asks otherwise.
    const MeshInstance3D crate = addAt(0.0F);
    EXPECT_TRUE(world.isCastingShadows(crate));
    world.setCastsShadows(crate, false);
    EXPECT_FALSE(world.isCastingShadows(crate));
    EXPECT_EQ(world.getInstances().castsShadows[0], 0);

    // An instance draws in the views until it asks to cast its shadows alone.
    EXPECT_FALSE(world.isShadowOnly(crate));
    world.setShadowOnly(crate, true);
    EXPECT_TRUE(world.isShadowOnly(crate));
    EXPECT_EQ(world.getInstances().shadowOnly[0], 1);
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

    std::vector<RenderWorld3D::Hit> hits;
    world.raycastAll(ray, hits, {});
    ASSERT_EQ(hits.size(), 2U);
    EXPECT_EQ(hits[0].instance, near);
    EXPECT_EQ(hits[1].instance, far);
    EXPECT_NEAR(hits[1].distance, 5.0F, 1e-5F);

    world.setVisible(near, false);
    world.raycastAll(ray, hits, {});
    ASSERT_EQ(hits.size(), 1U);
    EXPECT_EQ(hits[0].instance, far);
    const std::optional<RenderWorld3D::Hit> visible = world.raycast(ray, {});
    ASSERT_TRUE(visible.has_value());
    EXPECT_EQ(visible->instance, far);
    const std::optional<RenderWorld3D::Hit> hidden = world.raycast(ray, {.hidden = true});
    ASSERT_TRUE(hidden.has_value());
    EXPECT_EQ(hidden->instance, near);

    // A shadow only instance draws in no view, so a ray reaches it as it reaches a hidden one.
    world.setVisible(near, true);
    world.setShadowOnly(near, true);
    const std::optional<RenderWorld3D::Hit> seen = world.raycast(ray, {});
    ASSERT_TRUE(seen.has_value());
    EXPECT_EQ(seen->instance, far);
    const std::optional<RenderWorld3D::Hit> shadowOnly = world.raycast(ray, {.hidden = true});
    ASSERT_TRUE(shadowOnly.has_value());
    EXPECT_EQ(shadowOnly->instance, near);

    // Of two instances at one place, both casts answer the one with the lower slot first.
    const MeshInstance3D twin = world.add({.mesh = pickable, .materials = {material}, .transform = movedBy({0.0F, 0.0F, -4.0F})});
    const std::optional<RenderWorld3D::Hit> shared = world.raycast(ray, {});
    ASSERT_TRUE(shared.has_value());
    EXPECT_EQ(shared->instance, far);
    world.raycastAll(ray, hits, {});
    ASSERT_EQ(hits.size(), 2U);
    EXPECT_EQ(hits[0].instance, far);
    EXPECT_EQ(hits[1].instance, twin);
}

// A ray passes an instance and a copy that a scale of 0 along an axis squashes flat, such as a bar that grows from the ground, and meets what lies behind them.
TEST_F(RenderWorld3DTest, RaysPassWhatATransformSquashesFlat) {
    MeshData3D data;
    data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    data.indices = {0, 1, 2};
    const Mesh3D pickable = Mesh3D::create(device, data, {.pickable = true});
    const math::Mat4 flat = math::Mat4::compose({0.0F, 0.0F, -1.0F}, math::Quat::identity(), {1.0F, 0.0F, 1.0F});
    static_cast<void>(world.add({.mesh = pickable, .materials = {material}, .transform = flat}));
    const MeshInstance3D batch = world.add({.mesh = pickable, .materials = {material}});
    world.setBatch(batch, std::array{flat, movedBy({0.0F, 0.0F, -4.0F})});

    const std::optional<RenderWorld3D::Hit> hit = world.raycast({{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}}, {});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->instance, batch);
    EXPECT_EQ(hit->copy, 1U);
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

// A ray and a frustum pass what the planes of the groups, of the material and of the camera cut away, and meet what lies behind it. A group inside another one is cut by both, and what joined a group that leaves shows whole again.
TEST_F(RenderWorld3DTest, RaysPassWhatClipGroupsCutAway) {
    const math::Plane3D rightHalf{.normal = {1.0F, 0.0F, 0.0F}};
    const math::Plane3D upperHalf{.normal = {0.0F, 1.0F, 0.0F}};
    const Mesh3D shape = makeDeformed(false, false);
    const ClipGroup3D open = world.addClipGroup({.planes = {rightHalf}});
    const MeshInstance3D front = world.add({.mesh = shape, .materials = {material}, .transform = movedBy({0.0F, 0.0F, 1.0F}), .clipGroup = open});
    const MeshInstance3D back = world.add({.mesh = shape, .materials = {material}});
    // clang-format off
    const auto meet = [this](float x, const RenderWorld3D::RaycastOptions& options = {}) {
        const std::optional<RenderWorld3D::Hit> hit = world.raycast({{x, -0.5F, 5.0F}, {0.0F, 0.0F, -1.0F}}, options);
        return hit ? hit->instance : MeshInstance3D{};
    };
    // clang-format on
    EXPECT_EQ(meet(-0.3F), back);
    EXPECT_EQ(meet(0.3F), front);

    const ClipGroup3D inner = world.addClipGroup({.planes = {upperHalf}, .parent = open});
    world.joinClipGroup(front, inner);
    EXPECT_EQ(meet(0.3F), back);
    world.setClipGroup(inner, {.planes = {}, .parent = open});
    EXPECT_EQ(meet(-0.3F), back);
    EXPECT_EQ(meet(0.3F), front);

    Camera3D camera;
    camera.position = {0.0F, 0.0F, 5.0F};
    camera.clipPlanes = {{.normal = {0.0F, 0.0F, -1.0F}, .distance = -0.5F}};
    EXPECT_EQ(meet(0.3F, {.camera = &camera}), back);
    world.setMaterials(back, {Material3D::create({.clipPlanes = {upperHalf}})});
    EXPECT_FALSE(meet(0.3F, {.camera = &camera}).isValid());

    std::vector<RenderWorld3D::Reached> found;
    world.setClipGroup(open, {.planes = {{.normal = {1.0F, 0.0F, 0.0F}, .distance = 50.0F}}});
    world.queryFrustum(camera.getFrustum({0.0F, 0.0F, 400.0F, 400.0F}, {0.0F, 0.0F, 400.0F, 400.0F}), found, {});
    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(found[0].instance, back);

    world.removeClipGroup(open);
    EXPECT_FALSE(world.getClipGroup(inner).parent.isValid());
    EXPECT_EQ(meet(-0.3F), front);
    EXPECT_EQ(world.getClipGroupCount(), 1U);
}

// A ray from the cut side ends at the cap of a body where the body is solid behind it, through the middle of its faces, whose triangles share an edge there, too. It passes the cap over the hollow inside, from the kept side and where another plane cut the cap away, while faces whose material stays open bound no body.
TEST_F(RenderWorld3DTest, RaysEndAtTheCapsOfSolidBodies) {
    MeshData3D block = Primitives3D::box({.size = {2.0F, 2.0F, 2.0F}});
    const MeshData3D hollow = Primitives3D::box({.size = {0.8F, 0.8F, 0.8F}});
    const auto first = static_cast<std::uint32_t>(block.positions.size());
    const auto outside = static_cast<std::uint32_t>(block.indices.size());
    const auto within = static_cast<std::uint32_t>(hollow.indices.size());
    MeshData3D shell{.positions = block.positions, .indices = block.indices, .submeshes = {{.firstIndex = 0, .indexCount = outside}, {.firstIndex = outside, .indexCount = within, .material = 1}}};
    shell.positions.insert(shell.positions.end(), hollow.positions.begin(), hollow.positions.end());
    for (std::size_t index = 0; index < hollow.indices.size(); index += 3) {
        shell.indices.insert(shell.indices.end(), {first + hollow.indices[index], first + hollow.indices[index + 2], first + hollow.indices[index + 1]});
    }

    const ClipGroup3D open = world.addClipGroup({.planes = {{.normal = {0.0F, 0.0F, -1.0F}}}, .cap = material, .frame = movedBy({0.25F, 0.0F, 0.0F})});
    const MeshInstance3D body = world.add({.mesh = Mesh3D::create(device, block, {.pickable = true}), .materials = {material}, .clipGroup = open});
    // clang-format off
    const auto cast = [this](float x, float side) {
        return world.raycast({{x, 0.0F, side * 5.0F}, {0.0F, 0.0F, -side}}, {});
    };
    // clang-format on
    const std::optional<RenderWorld3D::Hit> capped = cast(0.0F, 1.0F);
    ASSERT_TRUE(capped);
    EXPECT_TRUE(capped->cap);
    EXPECT_EQ(capped->instance, body);
    EXPECT_NEAR(capped->distance, 5.0F, 1e-4F);
    EXPECT_NEAR(capped->normal.z, 1.0F, 1e-4F);
    EXPECT_NEAR(capped->uv.x, -0.25F, 1e-4F);

    const std::optional<RenderWorld3D::Hit> behind = cast(0.0F, -1.0F);
    ASSERT_TRUE(behind);
    EXPECT_FALSE(behind->cap);
    EXPECT_NEAR(behind->point.z, -1.0F, 1e-4F);

    world.setMesh(body, Mesh3D::create(device, shell, {.pickable = true}));
    const std::optional<RenderWorld3D::Hit> inside = cast(0.0F, 1.0F);
    ASSERT_TRUE(inside);
    EXPECT_FALSE(inside->cap);
    EXPECT_NEAR(inside->point.z, -0.4F, 1e-4F);
    EXPECT_TRUE(cast(0.7F, 1.0F)->cap);

    world.setMaterials(body, {material, Material3D::create({.clipCap = Material3D::ClipCap{}})});
    EXPECT_TRUE(cast(0.0F, 1.0F)->cap);
    world.setMaterials(body, {material});

    world.setClipGroup(open, {.planes = {{.normal = {0.0F, 0.0F, -1.0F}}, {.normal = {-1.0F, 0.0F, 0.0F}}}, .cap = material});
    EXPECT_FALSE(cast(0.7F, 1.0F));
    EXPECT_TRUE(cast(-0.7F, 1.0F)->cap);
}

// A group lies in groups of its own world alone and never in itself, and its planes have a direction and stay below the most that cut a draw.
TEST_F(RenderWorld3DTest, RefusesClipGroupsThatCannotCut) {
    RenderWorld3D other;
    const ClipGroup3D outer = world.addClipGroup({});
    const ClipGroup3D inner = world.addClipGroup({.parent = outer});
    EXPECT_THROW(world.setClipGroup(outer, {.parent = inner}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(other.addClipGroup({.parent = outer})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addClipGroup({.planes = {{.normal = {0.0F, 0.0F, 0.0F}}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addClipGroup({.planes = std::vector<math::Plane3D>(ClipPlanes3D::kMaxPlanes + 1)})), std::invalid_argument);
    EXPECT_THROW(world.joinClipGroup(addAt(0.0F), other.addClipGroup({})), std::invalid_argument);

    world.removeClipGroup(outer);
    EXPECT_THROW(static_cast<void>(world.getClipGroup(outer)), std::invalid_argument);
    EXPECT_NE(world.addClipGroup({}), outer);
}

// A ray over the triangle as it was made meets it once its skin, by matrices or by dual quaternions, or its morph target lifts its top vertex, and a copy of a batch bends with its instance.
TEST_F(RenderWorld3DTest, RaycastMeetsADeformedMeshInItsPose) {
    struct Case {
        const char* name;
        bool skin;
        bool dualQuaternions;
        bool batched;
    };

    const math::Ray3D ray{{0.0F, 1.5F, 1.0F}, {0.0F, 0.0F, -1.0F}};
    const std::array lifted{math::Mat4::identity(), movedBy({0.0F, 1.0F, 0.0F})};
    for (const Case& tested : std::to_array<Case>({{"Skin", true, false, false}, {"Dual quaternions", true, true, false}, {"Morph target", false, false, false}, {"Batch", true, false, true}})) {
        SCOPED_TRACE(tested.name);
        const MeshInstance3D instance = world.add({.mesh = makeDeformed(tested.skin, !tested.skin), .materials = {material}, .dualQuaternions = tested.dualQuaternions});
        if (tested.batched) {
            world.setBatch(instance, std::vector{movedBy({9.0F, 0.0F, 0.0F}), movedBy({0.0F, 0.0F, -2.0F})});
        }

        EXPECT_FALSE(world.raycast(ray, {}).has_value());
        if (tested.skin) {
            world.setPalette(instance, lifted);
        } else {
            world.setMorphWeights(instance, std::array{1.0F});
        }

        const std::optional<RenderWorld3D::Hit> hit = world.raycast(ray, {});
        ASSERT_TRUE(hit.has_value());
        EXPECT_EQ(hit->instance, instance);
        EXPECT_EQ(hit->copy, tested.batched ? 1U : 0U);
        EXPECT_NEAR(hit->distance, tested.batched ? 3.0F : 1.0F, 1e-5F);
        world.remove(instance);
    }
}

// A frustum through a rectangle of the view tells what it reaches by the triangles in the pose of the instance, never by the corners of its bounds, also where no vertex lies inside it, and a whole thing lies inside with every triangle.
TEST_F(RenderWorld3DTest, AFrustumFindsWhatItsTrianglesReach) {
    struct Case {
        const char* name;
        math::Rect2D part;
        bool reached;
        bool whole;
    };

    Camera3D camera;
    camera.position = {0.0F, 0.0F, 5.0F};
    camera.projection = Camera3D::Projection::Orthographic;
    camera.orthographicSize = 4.0F;
    const math::Rect2D destination{0.0F, 0.0F, 400.0F, 400.0F};
    const MeshInstance3D instance = world.add({.mesh = makeDeformed(false, true), .materials = {material}});
    std::vector<RenderWorld3D::Reached> found;
    for (const Case& tested : std::to_array<Case>({{"Empty corner of the bounds", {100.0F, 100.0F, 30.0F, 30.0F}, false, false}, {"Inside the triangle", {195.0F, 220.0F, 10.0F, 10.0F}, true, false}, {"Around the triangle", {90.0F, 90.0F, 220.0F, 220.0F}, true, true}, {"Beside the triangle", {320.0F, 100.0F, 50.0F, 200.0F}, false, false}})) {
        SCOPED_TRACE(tested.name);
        const math::Frustum3D frustum = camera.getFrustum(tested.part, destination);
        world.queryFrustum(frustum, found, {});
        EXPECT_EQ(found.size(), tested.reached ? 1U : 0U);
        world.queryFrustum(frustum, found, {.whole = true});
        EXPECT_EQ(found.size(), tested.whole ? 1U : 0U);
    }

    const math::Frustum3D above = camera.getFrustum({195.0F, 50.0F, 10.0F, 30.0F}, destination);
    world.queryFrustum(above, found, {});
    EXPECT_TRUE(found.empty());
    world.setMorphWeights(instance, std::array{1.0F});
    world.queryFrustum(above, found, {});
    EXPECT_EQ(found.size(), 1U);

    // One squashed flat, such as a thing that pops in from no size, meets no ray, so a selection leaves it out.
    world.setTransform(instance, math::Mat4::compose({}, {}, {1.0F, 1.0F, 0.0F}));
    world.queryFrustum(above, found, {});
    EXPECT_TRUE(found.empty());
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

// The sphere of a group follows the members of its first level, through the groups inside it, and a ray meets only what the group shows up close.
TEST_F(RenderWorld3DTest, MeasuresAGroupOfLevelsByTheMembersOfItsFirstLevel) {
    const LodGroup3D block = world.addLodGroup({.screenSizes = {0.2F}});
    const LodGroup3D house = world.addLodGroup({.screenSizes = {0.3F}, .lodGroup = block});
    const MeshInstance3D wall = addAt(-10.0F);
    const MeshInstance3D roof = addAt(10.0F);
    const MeshInstance3D joined = addAt(500.0F);
    for (const MeshInstance3D member : {wall, roof, joined}) {
        world.setMesh(member, makeDeformed(false, false));
    }

    world.joinLodGroup(wall, {.group = house});
    world.joinLodGroup(roof, {.group = block});
    world.joinLodGroup(joined, {.group = block, .level = 1});
    const float radius = world.getBounds(wall).radius;
    EXPECT_NEAR(world.getLodGroupBounds(block).center.x, 0.0F, 1e-4F);
    EXPECT_NEAR(world.getLodGroupBounds(block).radius, 10.0F + radius, 1e-3F);

    world.setTransform(wall, placedAt(-30.0F));
    EXPECT_NEAR(world.getLodGroupBounds(block).center.x, -10.0F, 1e-4F);
    EXPECT_NEAR(world.getLodGroupBounds(house).center.x, -30.0F, 1e-4F);

    const math::Ray3D ray{.origin = {500.0F, 0.0F, 5.0F}, .direction = {0.0F, 0.0F, -1.0F}};
    EXPECT_FALSE(world.raycast(ray, {}));
    world.joinLodGroup(joined, {});
    EXPECT_TRUE(world.raycast(ray, {}));

    // While the parts still load, the group shows the joined mesh, whose sphere it takes and which a ray meets.
    world.joinLodGroup(joined, {.group = block, .level = 1});
    world.setLodGroup(block, {.screenSizes = {0.2F}, .minLodLevel = 1});
    EXPECT_EQ(world.getLodGroupLevel(block), 1U);
    EXPECT_NEAR(world.getLodGroupBounds(block).center.x, 500.0F, 1e-3F);
    EXPECT_TRUE(world.raycast(ray, {}));
    EXPECT_FALSE(world.raycast({.origin = {10.0F, 0.0F, 5.0F}, .direction = {0.0F, 0.0F, -1.0F}}, {}));
    world.joinLodGroup(joined, {});

    // The members of a group that leaves show on their own, and the handles of the others hold.
    world.remove(roof);
    world.removeLodGroup(block);
    EXPECT_FALSE(world.containsLodGroup(block));
    EXPECT_FALSE(world.getLodGroup(house).lodGroup.isValid());
    EXPECT_EQ(world.getMembership(wall).group, house);
    EXPECT_EQ(world.getLodGroupCount(), 1U);
}

TEST_F(RenderWorld3DTest, RefusesGroupsOfLevelsThatCannotShow) {
    EXPECT_THROW(world.addLodGroup({.screenSizes = {0.2F, 0.4F}}), std::invalid_argument);
    EXPECT_THROW(world.addLodGroup({.screenSizes = {0.2F}, .lodBias = 0.0F}), std::invalid_argument);
    EXPECT_THROW(world.addLodGroup({.screenSizes = {0.2F}, .lodGroupLevel = 1}), std::invalid_argument);
    EXPECT_THROW(world.addLodGroup({.screenSizes = {0.2F}, .minLodLevel = 2}), std::invalid_argument);

    const LodGroup3D outer = world.addLodGroup({.screenSizes = {0.4F, 0.2F}});
    const LodGroup3D inner = world.addLodGroup({.screenSizes = {0.2F}, .lodGroup = outer});
    const MeshInstance3D far = addAt(0.0F);
    world.joinLodGroup(far, {.group = outer, .level = 2});
    EXPECT_THROW(world.joinLodGroup(far, {.group = outer, .level = 3}), std::invalid_argument);
    EXPECT_THROW(world.setLodGroup(outer, {.screenSizes = {0.4F}}), std::invalid_argument);
    EXPECT_THROW(world.setLodGroup(outer, {.screenSizes = {0.4F, 0.2F}, .lodGroup = inner}), std::invalid_argument);
    EXPECT_EQ(world.getMembership(far).level, 2U);

    LodGroup3D deepest = inner;
    for (std::uint32_t depth = 2; depth < LodGroups3D::kMaxDepth; ++depth) {
        deepest = world.addLodGroup({.screenSizes = {0.2F}, .lodGroup = deepest});
    }

    EXPECT_THROW(world.addLodGroup({.screenSizes = {0.2F}, .lodGroup = deepest}), std::invalid_argument);
}

// An outline belongs to its instance through every removal that moves it, the world counts the instances that draw one, and an outline that cannot draw is refused.
TEST_F(RenderWorld3DTest, KeepsTheOutlinesOfItsInstancesAndCountsThem) {
    const RenderWorld3D::Outline outline{.color = kRed, .width = 3.0F, .hiddenOpacity = 0.5F};
    const MeshInstance3D first = world.add({.mesh = mesh, .materials = {material}, .outline = outline});
    const MeshInstance3D second = addAt(1.0F);
    const MeshInstance3D third = addAt(2.0F);
    EXPECT_EQ(world.getOutline(first), outline);
    EXPECT_FALSE(world.getOutline(second).has_value());
    EXPECT_EQ(world.getOutlinedCount(), 1U);

    world.setOutline(third, RenderWorld3D::Outline{});
    EXPECT_EQ(world.getOutlinedCount(), 2U);
    world.remove(first);
    EXPECT_EQ(world.getOutlinedCount(), 1U);
    EXPECT_EQ(world.getOutline(third), RenderWorld3D::Outline{});
    world.setOutline(third, std::nullopt);
    EXPECT_EQ(world.getOutlinedCount(), 0U);

    EXPECT_THROW(world.setOutline(second, RenderWorld3D::Outline{.width = 0.0F}), std::invalid_argument);
    EXPECT_THROW(world.setOutline(second, RenderWorld3D::Outline{.width = RenderWorld3D::kMaxOutlineWidth + 1.0F}), std::invalid_argument);
    EXPECT_THROW(world.setOutline(second, RenderWorld3D::Outline{.hiddenOpacity = 1.5F}), std::invalid_argument);
    EXPECT_THROW(world.setOutline(second, RenderWorld3D::Outline{.color = {.r = 2.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.add({.mesh = mesh, .materials = {material}, .outline = RenderWorld3D::Outline{.width = -1.0F}})), std::invalid_argument);
    EXPECT_EQ(world.getOutlinedCount(), 0U);
    EXPECT_EQ(world.size(), 2U);
}

// The bounds of a batched instance hold every copy, placed in the space of the instance, and each change of the copies grows the revision of the batch.
TEST_F(RenderWorld3DTest, BoundsEveryCopyOfABatchAndCountsItsChanges) {
    const MeshInstance3D instance = addAt(10.0F);
    const std::vector<math::Mat4> copies{placedAt(-5.0F), placedAt(5.0F)};
    world.setBatch(instance, copies);
    ASSERT_TRUE(world.isBatched(instance));

    const math::Sphere3D& bounds = world.getBounds(instance);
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
    EXPECT_EQ(world.getBatch(instance).copies.transforms.size(), 3U);
    EXPECT_GT(world.getBatch(instance).revision, revision);

    world.clearBatch(instance);
    EXPECT_FALSE(world.isBatched(instance));
    EXPECT_NEAR(world.getBounds(instance).center.x, 10.0F, 1e-4F);
}

// A batch counts and bounds only its visible copies.
TEST_F(RenderWorld3DTest, LeavesTheHiddenCopiesOfABatchOut) {
    const MeshInstance3D instance = addAt(0.0F);
    world.setBatch(instance, Copies3D{.transforms = {placedAt(-5.0F), placedAt(5.0F), placedAt(50.0F)}, .visible = {1, 1, 0}});
    EXPECT_EQ(world.getBatch(instance).shown, 2U);
    EXPECT_EQ(world.getInstances().getCopyCount(0, false), 2U);
    EXPECT_NEAR(world.getBounds(instance).center.x, 0.0F, 1e-4F);

    world.setBatch(instance, Copies3D{.transforms = {placedAt(-5.0F)}, .visible = {0}});
    EXPECT_EQ(world.getBatch(instance).shown, 0U);
    EXPECT_EQ(world.getInstances().getCopyCount(0, false), 0U);
    EXPECT_TRUE(world.isBatched(instance));
}

// A ray passes a hidden copy of a batch and reaches it only when it asks for the hidden ones, also where the bounds of the visible copies end far from it.
TEST_F(RenderWorld3DTest, RaycastReachesHiddenCopiesOnlyWhenAsked) {
    MeshData3D data;
    data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    data.indices = {0, 1, 2};
    const MeshInstance3D crowd = world.add({.mesh = Mesh3D::create(device, data, {.pickable = true}), .materials = {material}});
    world.setBatch(crowd, Copies3D{.transforms = {placedAt(0.0F), placedAt(50.0F)}, .visible = {1, 0}});

    const math::Ray3D ray{{50.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}};
    EXPECT_FALSE(world.raycast(ray, {}).has_value());
    const std::optional<RenderWorld3D::Hit> hit = world.raycast(ray, {.hidden = true});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->copy, 1U);
}

// The lists of a batch come from floats too, and a list that does not fit leaves the batch as it was.
TEST_F(RenderWorld3DTest, ReadsTheListsOfABatchFromFloats) {
    const MeshInstance3D instance = addAt(0.0F);
    std::vector<float> matrices;
    for (const float x : {-1.0F, 1.0F}) {
        const math::Mat4 matrix = placedAt(x);
        matrices.insert(matrices.end(), matrix.values.begin(), matrix.values.end());
    }

    const std::array tints{1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.5F};
    const std::array customData{1.0F, 2.0F, 3.0F, 4.0F, 5.0F, 6.0F, 7.0F, 8.0F};
    const std::array attributes{1.0F, 0.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F, 0.0F, 3.0F, 0.0F, 0.0F, 0.0F, 4.0F, 0.0F, 0.0F, 0.0F};
    const std::array visible{0.0F, 1.0F};
    world.setBatch(instance, matrices, {.tints = tints, .customData = customData, .attributes = attributes, .visible = visible});
    const Copies3D copies = world.getBatch(instance).copies;
    EXPECT_EQ(copies.transforms, (std::vector<math::Mat4>{placedAt(-1.0F), placedAt(1.0F)}));
    EXPECT_EQ(copies.tints[1], (math::Color{0.0F, 0.0F, 1.0F, 0.5F}));
    EXPECT_EQ(copies.customData[1], (math::Vec4{5.0F, 6.0F, 7.0F, 8.0F}));
    EXPECT_EQ(copies.getAttributeCount(), 2U);
    EXPECT_EQ(copies.attributes[2].x, 3.0F);
    EXPECT_FALSE(copies.isVisible(0));
    EXPECT_TRUE(copies.isVisible(1));

    const std::span<const float> matrix(matrices.data(), 16);
    EXPECT_THROW(world.setBatch(instance, matrix, {.customData = customData}), std::invalid_argument);
    EXPECT_THROW(world.setBatch(instance, matrices, {.attributes = std::span<const float>(attributes).first(12)}), std::invalid_argument);
    EXPECT_THROW(world.setBatch(instance, matrices, {.attributes = std::span<const float>(attributes).first(3)}), std::invalid_argument);
    EXPECT_THROW(world.setBatch(instance, matrix, {.visible = visible}), std::invalid_argument);
    EXPECT_EQ(world.getBatch(instance).copies, copies);
}

// An instance holds a few attributes of its own, and the world lists the instances whose own or whose copies hold some, whatever place they move to.
TEST_F(RenderWorld3DTest, ListsTheInstancesThatHoldAttributes) {
    const MeshInstance3D plain = addAt(0.0F);
    const MeshInstance3D painted = addAt(1.0F);
    const MeshInstance3D crowd = addAt(2.0F);
    EXPECT_TRUE(world.getAttributed().empty());

    const std::array<math::Vec4, 2> values{math::Vec4{1.0F, 2.0F, 3.0F, 4.0F}, math::Vec4{5.0F, 6.0F, 7.0F, 8.0F}};
    world.setAttributes(painted, values);
    world.setBatch(crowd, Copies3D{.transforms = {placedAt(0.0F)}, .attributes = {values[0]}});
    EXPECT_EQ(world.getAttributed().size(), 2U);
    EXPECT_TRUE(std::ranges::equal(world.getAttributes(painted), values));

    const std::uint64_t version = world.getAttributesVersion();
    world.setAttributes(painted, values);
    EXPECT_EQ(world.getAttributesVersion(), version);

    world.remove(plain);
    EXPECT_GT(world.getAttributesVersion(), version);
    ASSERT_EQ(world.getAttributed().size(), 2U);
    for (const std::uint32_t place : world.getAttributed()) {
        EXPECT_LT(place, world.size());
    }

    world.clearBatch(crowd);
    world.setAttributes(painted, {});
    EXPECT_TRUE(world.getAttributed().empty());
    EXPECT_THROW(world.setAttributes(painted, std::vector<math::Vec4>(Copies3D::kMaxAttributes + 1)), std::invalid_argument);

    // A place in the light map joins the attributes, while the whole map needs none.
    world.setLightMapPlace(painted, {0.5F, 0.0F, 0.5F, 1.0F});
    EXPECT_EQ(world.getAttributed().size(), 1U);
    world.setLightMapPlace(painted, Copies3D::kWholeLightMap);
    EXPECT_TRUE(world.getAttributed().empty());
    EXPECT_THROW(world.setLightMapPlace(painted, {0.0F, 0.0F, -1.0F, 1.0F}), std::invalid_argument);

    // The records of a compute program hold no place, so their copies would all show the whole map.
    const graphics::Buffer records = device.createBuffer(WrittenCopies3D::kRecordSize, {.usage = {.vertex = true, .storage = true}, .update = gpu::Device::BufferUpdate::Dynamic});
    const WrittenCopies3D written{.records = records, .count = 1, .bounds = {{0.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 1.0F}}};
    world.setBatch(painted, written);
    EXPECT_THROW(world.setLightMapPlace(painted, {0.5F, 0.0F, 0.5F, 1.0F}), std::invalid_argument);
    world.clearBatch(painted);
    world.setLightMapPlace(painted, {0.5F, 0.0F, 0.5F, 1.0F});
    EXPECT_THROW(world.setBatch(painted, written), std::invalid_argument);
}

TEST_F(RenderWorld3DTest, RefusesABatchWhoseTintsOrNumbersDoNotFit) {
    const MeshInstance3D instance = addAt(0.0F);
    EXPECT_THROW(world.setBatch(instance, Copies3D{.transforms = {placedAt(0.0F), placedAt(1.0F)}, .tints = {kRed}}), std::invalid_argument);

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

// An instance of a skinned or morphed mesh starts with the identity for each joint and no weight on any target, which shows the mesh as it was made, and its sphere holds the spheres of its joints.
TEST_F(RenderWorld3DTest, StartsADeformedInstanceInTheShapeItsMeshWasMadeIn) {
    const MeshInstance3D plain = addAt(0.0F);
    const MeshInstance3D instance = world.add({.mesh = makeDeformed(true, true), .materials = {material}});
    EXPECT_EQ(deformedPlaces(), (std::vector<std::uint32_t>{1}));
    EXPECT_TRUE(world.getPalette(plain).empty());
    EXPECT_TRUE(world.getMorphWeights(plain).empty());

    const std::span<const float> palette = world.getPalette(instance);
    ASSERT_EQ(palette.size(), 2 * animation3d::Skin3D::kRowFloats);
    EXPECT_EQ(palette[12], 1.0F);
    EXPECT_EQ(palette[12 + 5], 1.0F);
    EXPECT_EQ(palette[12 + 10], 1.0F);
    EXPECT_EQ(palette[12 + 7], 0.0F);
    ASSERT_EQ(world.getMorphWeights(instance).size(), 1U);
    EXPECT_EQ(world.getMorphWeights(instance)[0], 0.0F);

    // Joint 0 holds the lower vertices in a sphere of one meter around their middle, and joint 1 the top vertex alone.
    const math::Sphere3D& bounds = world.getBounds(instance);
    EXPECT_FLOAT_EQ(bounds.center.y, -0.5F);
    EXPECT_FLOAT_EQ(bounds.radius, 1.5F);
}

// A palette and morph weights that differ from those of the instance each take a new version, while a pose that rests keeps it, so nothing sends it again, and the sphere of the instance follows the spheres of its joints and grows by the farthest that the weights move a vertex.
TEST_F(RenderWorld3DTest, BendsAnInstanceByItsPaletteAndMovesItsBounds) {
    const MeshInstance3D instance = world.add({.mesh = makeDeformed(true, true), .materials = {material}, .transform = placedAt(4.0F)});
    const std::uint32_t added = world.getInstances().deformVersions[0];
    const std::array palette{math::Mat4::identity(), movedBy({0.0F, 2.0F, 0.0F})};
    world.setPalette(instance, palette);
    const std::uint32_t bent = world.getInstances().deformVersions[0];
    EXPECT_NE(bent, added);
    world.setPalette(instance, palette);
    EXPECT_EQ(world.getInstances().deformVersions[0], bent);
    EXPECT_EQ(world.getPalette(instance)[12 + 7], 2.0F);
    EXPECT_FLOAT_EQ(world.getBounds(instance).center.x, 4.0F);
    EXPECT_FLOAT_EQ(world.getBounds(instance).center.y, 0.5F);
    EXPECT_FLOAT_EQ(world.getBounds(instance).radius, 2.5F);

    const std::array weights{1.0F};
    world.setMorphWeights(instance, weights);
    const std::uint32_t weighed = world.getInstances().deformVersions[0];
    EXPECT_NE(weighed, bent);
    world.setMorphWeights(instance, weights);
    EXPECT_EQ(world.getInstances().deformVersions[0], weighed);
    EXPECT_FLOAT_EQ(world.getBounds(instance).center.y, 0.5F);
    EXPECT_FLOAT_EQ(world.getBounds(instance).radius, 3.5F);

    // The rows of a float buffer bend it alike, and a palette of more joints than the mesh names gives it its first joints.
    std::vector<float> rows(2 * animation3d::Skin3D::kRowFloats);
    animation3d::Skin3D::writeRows(palette, rows);
    rows[12 + 7] = 5.0F;
    world.setPalette(instance, rows);
    EXPECT_EQ(world.getPalette(instance)[12 + 7], 5.0F);

    const std::array longer{movedBy({1.0F, 0.0F, 0.0F}), math::Mat4::identity(), movedBy({0.0F, 9.0F, 0.0F})};
    world.setPalette(instance, longer);
    EXPECT_EQ(world.getPalette(instance).size(), 2 * animation3d::Skin3D::kRowFloats);
    EXPECT_EQ(world.getPalette(instance)[3], 1.0F);
    EXPECT_EQ(world.getPalette(instance)[12 + 7], 0.0F);
}

// The palette of a pose is the model matrix of each bone times the inverse bind matrix of its joint.
TEST_F(RenderWorld3DTest, PosesAnInstanceByASkinAndAPose) {
    const auto skeleton = std::make_shared<const animation3d::Skeleton3D>(std::vector<animation3d::Skeleton3D::Bone>{{.name = "root"}, {.name = "tip", .parent = 0, .rest = {.position = {0.0F, 1.0F, 0.0F}, .rotation = math::Quat::identity()}}});
    const animation3d::Skin3D skin(skeleton, {{.bone = 0, .inverseBindMatrix = math::Mat4::identity()}, {.bone = 1, .inverseBindMatrix = movedBy({0.0F, -1.0F, 0.0F})}});
    animation3d::Pose3D pose(skeleton);
    pose.getLocalTransforms()[1].position = {0.0F, 3.0F, 0.0F};
    pose.computeModelMatrices();

    const MeshInstance3D instance = world.add({.mesh = makeDeformed(true, false), .materials = {material}});
    world.setPose(instance, skin, pose);
    EXPECT_FLOAT_EQ(world.getPalette(instance)[7], 0.0F);
    EXPECT_FLOAT_EQ(world.getPalette(instance)[12 + 7], 2.0F);
}

// The deformed places follow removals, which carry the palette of the moved instance, and changes of mesh, which start the palette and weights again.
TEST_F(RenderWorld3DTest, KeepsTheDeformedPlacesThroughRemovalsAndMeshChanges) {
    const Mesh3D skinned = makeDeformed(true, false);
    const MeshInstance3D plain = addAt(0.0F);
    const MeshInstance3D first = world.add({.mesh = skinned, .materials = {material}});
    const MeshInstance3D last = world.add({.mesh = skinned, .materials = {material}});
    const std::array palette{movedBy({0.0F, 0.0F, 3.0F}), math::Mat4::identity()};
    world.setPalette(last, palette);
    EXPECT_EQ(deformedPlaces(), (std::vector<std::uint32_t>{1, 2}));

    world.remove(plain);
    EXPECT_EQ(deformedPlaces(), (std::vector<std::uint32_t>{0, 1}));
    EXPECT_EQ(world.getPalette(last)[11], 3.0F);

    world.setMesh(first, mesh);
    EXPECT_EQ(deformedPlaces(), (std::vector<std::uint32_t>{0}));
    EXPECT_TRUE(world.getPalette(first).empty());

    const std::uint32_t before = world.getInstances().deformVersions[0];
    world.setMesh(last, makeDeformed(true, true));
    EXPECT_NE(world.getInstances().deformVersions[0], before);
    EXPECT_EQ(world.getPalette(last)[11], 0.0F);
    EXPECT_EQ(world.getMorphWeights(last).size(), 1U);

    world.remove(last);
    EXPECT_TRUE(world.getDeformed().empty());
}

// The copies of a batch take the palette and the weights of their instance, so the sphere of the batch grows by what they move the mesh times the longest axis that a copy scales.
TEST_F(RenderWorld3DTest, GrowsTheBoundsOfABatchByTheDeformationOfItsMesh) {
    const MeshInstance3D instance = world.add({.mesh = makeDeformed(false, true), .materials = {material}, .transform = placedAt(10.0F)});
    const std::vector<math::Mat4> copies{placedAt(-5.0F, {2.0F, 2.0F, 2.0F}), placedAt(5.0F)};
    world.setBatch(instance, copies);
    const math::Sphere3D rest = world.getBounds(instance);
    EXPECT_FLOAT_EQ(world.getBatch(instance).scale, 2.0F);

    world.setMorphWeights(instance, std::array{0.5F});
    EXPECT_FLOAT_EQ(world.getBounds(instance).center.x, rest.center.x);
    EXPECT_FLOAT_EQ(world.getBounds(instance).radius, rest.radius + 1.0F);

    world.setMorphWeights(instance, std::array{-1.0F});
    EXPECT_FLOAT_EQ(world.getBounds(instance).radius, rest.radius + 2.0F);

    world.clearBatch(instance);
    world.setMorphWeights(instance, std::array{0.0F});
    EXPECT_FLOAT_EQ(world.getBounds(instance).center.x, 10.0F);
}

// An instance that bends by dual quaternions refuses a palette that scales an axis of a joint to zero and keeps the palette it held, and a posed instance with such a joint cannot turn them on.
TEST_F(RenderWorld3DTest, RefusesAJointScaledToZeroWhileItBendsByDualQuaternions) {
    const MeshInstance3D instance = world.add({.mesh = makeDeformed(true, false), .materials = {material}, .dualQuaternions = true});
    EXPECT_TRUE(world.hasDualQuaternions(instance));
    EXPECT_EQ(world.getInstances().dualQuaternions[0], 1);

    const std::array collapsed{math::Mat4::identity(), math::Mat4::compose({}, math::Quat::identity(), {1.0F, 0.0F, 1.0F})};
    EXPECT_THROW(world.setPalette(instance, collapsed), std::invalid_argument);
    EXPECT_EQ(world.getPalette(instance)[12 + 5], 1.0F);

    const std::uint32_t version = world.getInstances().deformVersions[0];
    world.setDualQuaternions(instance, false);
    EXPECT_NE(world.getInstances().deformVersions[0], version);
    world.setPalette(instance, collapsed);
    EXPECT_THROW(world.setDualQuaternions(instance, true), std::invalid_argument);
    EXPECT_FALSE(world.hasDualQuaternions(instance));
}

TEST_F(RenderWorld3DTest, RefusesPalettesAndWeightsItsMeshCannotTake) {
    const MeshInstance3D plain = addAt(0.0F);
    const MeshInstance3D skinned = world.add({.mesh = makeDeformed(true, false), .materials = {material}});
    const MeshInstance3D morphed = world.add({.mesh = makeDeformed(false, true), .materials = {material}});
    const std::array two{math::Mat4::identity(), math::Mat4::identity()};
    const std::array one{math::Mat4::identity()};
    const std::array weight{0.5F};
    EXPECT_THROW(world.setPalette(plain, two), std::invalid_argument);
    EXPECT_THROW(world.setPalette(morphed, two), std::invalid_argument);
    EXPECT_THROW(world.setPalette(skinned, one), std::invalid_argument);
    EXPECT_THROW(world.setPalette(skinned, std::vector<float>(13, 0.0F)), std::invalid_argument);
    EXPECT_THROW(world.setMorphWeights(skinned, weight), std::invalid_argument);
    EXPECT_THROW(world.setMorphWeights(morphed, std::array{0.5F, 0.5F}), std::invalid_argument);

    std::array bad = two;
    bad[1] = movedBy({std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F});
    EXPECT_THROW(world.setPalette(skinned, bad), std::invalid_argument);
    EXPECT_THROW(world.setMorphWeights(morphed, std::array{std::numeric_limits<float>::infinity()}), std::invalid_argument);
    EXPECT_EQ(world.getPalette(skinned)[3], 0.0F);
    EXPECT_EQ(world.getMorphWeights(morphed)[0], 0.0F);
}

// A part keeps its instances in the one world that holds it, which prepares it and takes them out when the part leaves or the world ends.
TEST_F(RenderWorld3DTest, HoldsPartsThatKeepInstancesOfTheirOwn) {
    const auto beacon = std::make_shared<Beacon>(mesh, material);
    world.addPart(beacon);
    EXPECT_TRUE(beacon->isInWorld(world));
    EXPECT_EQ(world.size(), 0U);
    world.prepareParts();
    world.prepareParts();
    EXPECT_EQ(beacon->prepared, 2);
    EXPECT_EQ(world.size(), 1U);

    {
        RenderWorld3D other;
        EXPECT_THROW(other.addPart(beacon), std::invalid_argument);
        EXPECT_THROW(world.addPart(nullptr), std::invalid_argument);
        other.removePart(*beacon);
        EXPECT_TRUE(beacon->isInWorld(world));

        world.removePart(*beacon);
        EXPECT_EQ(world.size(), 0U);
        EXPECT_EQ(world.getPartCount(), 0U);
        other.addPart(beacon);
        other.prepareParts();
        EXPECT_TRUE(beacon->isInWorld(other));
    }

    EXPECT_FALSE(beacon->isInWorld());
    EXPECT_FALSE(beacon->instance.has_value());
}

// The instances of a part take its clip group as the world prepares it, those that came later too, and let go of it with the part.
TEST_F(RenderWorld3DTest, GivesTheClipGroupOfAPartToItsInstances) {
    const ClipGroup3D open = world.addClipGroup({.planes = {{.normal = {1.0F, 0.0F, 0.0F}}}});
    const MeshInstance3D other = addAt(0.0F);
    const auto beacon = std::make_shared<Beacon>(mesh, material);
    beacon->setClipGroup(open);
    world.addPart(beacon);
    world.prepareParts();
    EXPECT_EQ(world.getJoinedClipGroup(*beacon->instance), open);
    EXPECT_FALSE(world.getJoinedClipGroup(other).isValid());

    world.remove(*std::exchange(beacon->instance, std::nullopt));
    world.prepareParts();
    EXPECT_EQ(world.getJoinedClipGroup(*beacon->instance), open);

    beacon->setClipGroup({});
    world.prepareParts();
    EXPECT_FALSE(world.getJoinedClipGroup(*beacon->instance).isValid());
}

// A pointer reaches the part that its ray meets, stays with it from its press to its release wherever the ray goes, and leaves it once it points elsewhere.
TEST_F(RenderWorld3DTest, HandsPointersToThePartsThatTheirRaysMeet) {
    using Kind = ui::PointerEvent::Kind;
    using Heard = Listener::Heard;
    MeshData3D data;
    data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    data.indices = {0, 1, 2};
    const auto part = std::make_shared<Listener>(Mesh3D::create(device, data, {.pickable = true}), material);
    world.addPart(part);
    world.prepareParts();
    const math::Ray3D at{{0.0F, 0.0F, 2.0F}, {0.0F, 0.0F, -1.0F}};
    const math::Ray3D beside{{5.0F, 0.0F, 2.0F}, {0.0F, 0.0F, -1.0F}};
    const auto send = [this](Kind kind, const math::Ray3D& ray) { return world.point({.kind = kind}, ray, {}); };

    EXPECT_FALSE(send(Kind::Move, beside));
    EXPECT_FALSE(world.hasPointers());
    EXPECT_TRUE(send(Kind::Move, at));
    EXPECT_TRUE(world.hasPointers());
    EXPECT_TRUE(send(Kind::Down, at));
    EXPECT_TRUE(send(Kind::Move, beside));
    EXPECT_TRUE(send(Kind::Up, beside));
    EXPECT_FALSE(world.hasPointers());
    EXPECT_EQ(part->heard, (std::vector<Heard>{{Kind::Move, true}, {Kind::Down, true}, {Kind::Move, false}, {Kind::Up, false}}));

    // A device that goes away in a press cancels it, and one that hovers leaves.
    part->heard.clear();
    EXPECT_TRUE(send(Kind::Down, at));
    EXPECT_FALSE(send(Kind::Leave, at));
    EXPECT_EQ(part->heard, (std::vector<Heard>{{Kind::Down, true}, {Kind::Cancel, false}, {Kind::Leave, false}}));

    // A press that the part leaves goes on to the caller, a finger reaches only the part that it goes down on, and the layers of the caller choose what its ray meets.
    part->heard.clear();
    part->takes = false;
    EXPECT_FALSE(send(Kind::Down, at));
    EXPECT_FALSE(world.point({.kind = Kind::Down}, at, {.layers = 0U}));
    static_cast<void>(send(Kind::Leave, at));
    part->takes = true;
    part->heard.clear();
    EXPECT_FALSE(world.point({.id = 3, .kind = Kind::Move, .device = ui::PointerEvent::Device::Touch}, at, {}));
    EXPECT_TRUE(part->heard.empty());

    // A part that leaves the world takes its pointers along.
    EXPECT_TRUE(send(Kind::Down, at));
    world.removePart(*part);
    static_cast<void>(send(Kind::Up, at));
    EXPECT_FALSE(world.hasPointers());
}

// A character on the screen that takes other clothes goes on with its mesh in the pose that it stands in while the programs of the next mesh compile, and in the pose of that one once the app gives it, so it never falls back into the pose that its skeleton was made in.
TEST_F(RenderWorld3DTest, GoesOnWithTheMeshOfACharacterInItsPose) {
    MeshData3D data;
    data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    data.colors.assign(3, kRed);
    data.indices = {0, 1, 2};
    const std::vector<float> weights{1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F};
    const animation3d::SkinWeights3D skin(4, std::vector<std::uint16_t>(12, 0), weights, 1);
    const Mesh3D painted = Mesh3D::create(device, data, {.skinWeights = &skin});
    data.colors.clear();
    const Mesh3D plain = Mesh3D::create(device, data, {.skinWeights = &skin});
    const MeshInstance3D figure = world.add({.mesh = plain, .materials = {material}});
    world.setPalette(figure, std::array{placedAt(2.0F)});
    world.clearJoined();
    world.setShown(true);
    // clang-format off
    const auto drawnCenter = [this] {
        world.showKept(true);
        const float center = world.getInstances().bounds.front().center.x;
        world.showKept(false);
        return center;
    };
    // clang-format on

    world.setMesh(figure, painted);
    EXPECT_EQ(world.getMesh(figure), painted);
    EXPECT_FLOAT_EQ(world.getBounds(figure).center.x, 0.0F);
    EXPECT_FLOAT_EQ(drawnCenter(), 2.0F) << "The mesh on the screen lost its pose.";

    world.setPalette(figure, std::array{placedAt(5.0F)});
    EXPECT_FLOAT_EQ(drawnCenter(), 5.0F) << "The mesh on the screen stopped moving.";
    EXPECT_FLOAT_EQ(world.getBounds(figure).center.x, 5.0F);

    world.setAwaitsPipelines(figure, false);
    EXPECT_FALSE(world.isRedressing(figure));
    EXPECT_FLOAT_EQ(drawnCenter(), 5.0F);
}

} // namespace haylen::graphics3d
