#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/spatial/MeshBvh3D.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "support/GltfFiles.hpp"
#include "support/PhysicsShapeInputs.hpp"

namespace haylen::physics3d {

class CollisionShape3DTest : public ::testing::Test {
  protected:
    // A backend of another name, which makes the shapes of the backend it wraps, so shapes of two backends meet.
    class OtherBackend final : public Backend3D {
      public:
        [[nodiscard]] std::string_view getName() const noexcept override {
            return "other";
        }
        [[nodiscard]] std::unique_ptr<Simulation3D> createSimulation(const WorldSettings3D&, core::JobSystem*) override {
            return nullptr;
        }

      protected:
        [[nodiscard]] std::shared_ptr<const CollisionShape3D> buildShape(const CollisionShape3D::Settings&) const override {
            return nullptr;
        }
        [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> buildSoftBodyShape(const SoftBodyShape3D::Settings&) const override {
            return nullptr;
        }
    };

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry, float density = 1000.0F) const {
        return backend->createShape({.geometry = std::move(geometry), .density = density});
    }

    // Returns the message of the `std::invalid_argument` that making the shape throws, or an empty text when it throws none.
    [[nodiscard]] std::string refusal(CollisionShape3D::Geometry geometry) const {
        try {
            static_cast<void>(make(std::move(geometry)));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    // The direction that the front of a triangle faces.
    [[nodiscard]] static math::Vec3 normalOf(const CollisionShape3D::Mesh& mesh, std::size_t triangle) {
        std::array<math::Vec3, 3> corners;
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            const std::size_t first = static_cast<std::size_t>(mesh.indices[triangle * 3 + corner]) * 3;
            corners[corner] = {mesh.positions[first], mesh.positions[first + 1], mesh.positions[first + 2]};
        }

        return math::Vec3::cross(corners[1] - corners[0], corners[2] - corners[0]).getNormalized();
    }

    // The eight corners of a box of the size around the origin.
    [[nodiscard]] static std::vector<math::Vec3> box(math::Vec3 size) {
        std::vector<math::Vec3> corners = cubeCorners();
        for (math::Vec3& corner : corners) {
            corner *= size;
        }

        return corners;
    }

    // The eight corners of a cube of one meter around the origin.
    [[nodiscard]] static std::vector<math::Vec3> cubeCorners() {
        std::vector<math::Vec3> corners;
        for (int corner = 0; corner < 8; ++corner) {
            corners.push_back({(corner & 1) != 0 ? 0.5F : -0.5F, (corner & 2) != 0 ? 0.5F : -0.5F, (corner & 4) != 0 ? 0.5F : -0.5F});
        }

        return corners;
    }

    [[nodiscard]] static gltf::GltfDocument3D readGltf(std::string_view path) {
        static const std::unique_ptr<io::Package> files = io::Package::openFolder(test::GltfFiles::getFolder());
        return gltf::GltfReader3D::read(*files, path);
    }

    // Returns the message of the `std::invalid_argument` that the call throws, or an empty text when it throws none.
    template <typename Call> [[nodiscard]] static std::string refusalOf(Call call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    // A floor of two triangles, ten meters on each side.
    [[nodiscard]] static CollisionShape3D::Mesh floorMesh() {
        return {.positions = {-5.0F, 0.0F, -5.0F, 5.0F, 0.0F, -5.0F, 5.0F, 0.0F, 5.0F, -5.0F, 0.0F, 5.0F}, .indices = {0, 2, 1, 0, 3, 2}};
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
};

TEST_F(CollisionShape3DTest, GivesEachPrimitiveTheVolumeMassAndBoundsOfItsSize) {
    const std::shared_ptr<const CollisionShape3D> sphere = make(CollisionShape3D::Sphere{.radius = 0.5F});
    EXPECT_EQ(sphere->getKind(), CollisionShape3D::Kind::Sphere);
    EXPECT_EQ(sphere->getBackendName(), "jolt");
    EXPECT_NEAR(sphere->getVolume(), 4.0F / 3.0F * math::Math::kPi * 0.125F, 1.0e-4F);
    EXPECT_NEAR(sphere->getMass(), sphere->getVolume() * 1000.0F, 0.1F);
    EXPECT_NEAR(sphere->getBounds().max.y, 0.5F, 1.0e-5F);

    const std::shared_ptr<const CollisionShape3D> box = make(CollisionShape3D::Box{.size = {2.0F, 1.0F, 0.5F}}, 500.0F);
    EXPECT_NEAR(box->getVolume(), 1.0F, 1.0e-4F);
    EXPECT_NEAR(box->getMass(), 500.0F, 0.05F);
    EXPECT_NEAR(box->getBounds().min.x, -1.0F, 1.0e-5F);
    EXPECT_NEAR(box->getBounds().max.z, 0.25F, 1.0e-5F);

    const std::shared_ptr<const CollisionShape3D> wall = make(CollisionShape3D::Box{.size = {0.02F, 2.0F, 2.0F}});
    EXPECT_NEAR(wall->getBounds().max.x, 0.01F, 1.0e-5F);

    const std::shared_ptr<const CollisionShape3D> capsule = make(CollisionShape3D::Capsule{.height = 2.0F, .radius = 0.25F});
    EXPECT_NEAR(capsule->getBounds().max.y, 1.0F, 1.0e-5F);
    EXPECT_NEAR(capsule->getVolume(), math::Math::kPi * 0.0625F * 1.5F + 4.0F / 3.0F * math::Math::kPi * 0.015625F, 1.0e-4F);

    const std::shared_ptr<const CollisionShape3D> cylinder = make(CollisionShape3D::Cylinder{.height = 2.0F, .radius = 0.5F});
    EXPECT_NEAR(cylinder->getVolume(), math::Math::kPi * 0.25F * 2.0F, 1.0e-3F);
    EXPECT_NEAR(cylinder->getBounds().max.y, 1.0F, 1.0e-5F);

    const std::shared_ptr<const CollisionShape3D> taperedCylinder = make(CollisionShape3D::TaperedCylinder{.height = 1.0F, .topRadius = 0.25F, .bottomRadius = 0.5F});
    EXPECT_NEAR(taperedCylinder->getBounds().max.x, 0.5F, 1.0e-4F);
    EXPECT_LT(taperedCylinder->getCenterOfMass().y, 0.0F);

    const std::shared_ptr<const CollisionShape3D> taperedCapsule = make(CollisionShape3D::TaperedCapsule{.height = 2.0F, .topRadius = 0.2F, .bottomRadius = 0.4F});
    EXPECT_NEAR(taperedCapsule->getBounds().max.y - taperedCapsule->getBounds().min.y, 2.0F, 1.0e-4F);
    EXPECT_TRUE(taperedCapsule->isSolid());
}

// A compound whose child stands off its origin, such as the capsule of a character lifted by half its height, keeps its bounds in its own space, so the feet of the character are at its origin.
TEST_F(CollisionShape3DTest, KeepsTheBoundsOfAShapeOffItsCenterOfMassInItsOwnSpace) {
    const std::shared_ptr<const CollisionShape3D> capsule = make(CollisionShape3D::Capsule{.height = 1.8F, .radius = 0.3F});
    const std::shared_ptr<const CollisionShape3D> standing = make(CollisionShape3D::StaticCompound{.children = {{.shape = capsule, .position = {0.0F, 0.9F, 0.0F}}}});
    EXPECT_NEAR(standing->getCenterOfMass().y, 0.9F, 1.0e-4F);
    EXPECT_NEAR(standing->getBounds().min.y, 0.0F, 1.0e-4F);
    EXPECT_NEAR(standing->getBounds().max.y, 1.8F, 1.0e-4F);

    const std::shared_ptr<const CollisionShape3D> box = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}});
    const std::shared_ptr<const CollisionShape3D> lopsided = make(CollisionShape3D::StaticCompound{.children = {{.shape = box}, {.shape = box, .position = {3.0F, 0.0F, 0.0F}}}});
    EXPECT_NEAR(lopsided->getBounds().min.x, -0.5F, 1.0e-4F);
    EXPECT_NEAR(lopsided->getBounds().max.x, 3.5F, 1.0e-4F);
}

// The triangles of a box cover its six faces and face out, and those of a compound whose center of mass lies off its origin stay in the space of the shape.
TEST_F(CollisionShape3DTest, GivesTheTrianglesOfItsSurfaceInItsOwnSpace) {
    const std::vector<math::Vec3> box = make(CollisionShape3D::Box{.size = {1.0F, 2.0F, 3.0F}, .convexRadius = 0.0F})->getTriangles();
    ASSERT_EQ(box.size(), 36U);
    float area = 0.0F;
    for (std::size_t corner = 0; corner < box.size(); corner += 3) {
        const math::Vec3 face = math::Vec3::cross(box[corner + 1] - box[corner], box[corner + 2] - box[corner]);
        const math::Vec3 middle = (box[corner] + box[corner + 1] + box[corner + 2]) / 3.0F;
        area += face.getLength() * 0.5F;
        EXPECT_GT(math::Vec3::dot(face, middle), 0.0F);
    }
    EXPECT_NEAR(area, 22.0F, 1.0e-3F);

    const std::shared_ptr<const CollisionShape3D> ball = make(CollisionShape3D::Sphere{.radius = 0.5F});
    const std::shared_ptr<const CollisionShape3D> pair = backend->createShape({.geometry = CollisionShape3D::StaticCompound{.children = {{.shape = ball, .position = {2.0F, 0.0F, 0.0F}}, {.shape = ball, .position = {3.0F, 0.0F, 0.0F}}}}});
    const std::vector<math::Vec3> corners = pair->getTriangles();
    ASSERT_FALSE(corners.empty());
    float lowest = corners.front().x;
    float highest = corners.front().x;
    for (const math::Vec3 corner : corners) {
        lowest = std::min(lowest, corner.x);
        highest = std::max(highest, corner.x);
    }
    EXPECT_NEAR(lowest, 1.5F, 0.02F);
    EXPECT_NEAR(highest, 3.5F, 0.02F);
}

TEST_F(CollisionShape3DTest, BuildsTheConvexHullOfItsPoints) {
    std::vector<math::Vec3> points = cubeCorners();
    points.push_back({0.0F, 0.0F, 0.0F});
    points.push_back({0.1F, -0.2F, 0.3F});
    const std::shared_ptr<const CollisionShape3D> hull = make(CollisionShape3D::ConvexHull{.points = points, .convexRadius = 0.0F});
    EXPECT_EQ(hull->getKind(), CollisionShape3D::Kind::ConvexHull);
    EXPECT_NEAR(hull->getVolume(), 1.0F, 1.0e-3F);
    EXPECT_NEAR(hull->getMass(), 1000.0F, 1.0F);
    EXPECT_NEAR(hull->getCenterOfMass().getLength(), 0.0F, 1.0e-4F);
}

// The cube of the node "Box" has a scale of 1, -3 and 0.5 under a parent of scale 2, so its shapes measure 2, 6 and 1 meters.
TEST_F(CollisionShape3DTest, MakesShapesOfTheMeshesOfGltfNodesSizedByTheirScaleInTheWorld) {
    const gltf::GltfDocument3D scaled = readGltf("scaled-nodes.glb");
    const CollisionShape3D::Mesh triangles = CollisionShape3D::Mesh::fromGltf(scaled, 1);
    EXPECT_EQ(triangles.indices.size(), 36U);
    const math::Box3D bounds = make(triangles)->getBounds();
    EXPECT_NEAR(bounds.max.x, 1.0F, 1.0e-4F);
    EXPECT_NEAR(bounds.max.y, 3.0F, 1.0e-4F);
    EXPECT_NEAR(bounds.max.z, 0.5F, 1.0e-4F);

    CollisionShape3D::ConvexHull hull = CollisionShape3D::ConvexHull::fromGltf(scaled, 1);
    hull.convexRadius = 0.0F;
    EXPECT_NEAR(make(hull)->getVolume(), 12.0F, 1.0e-3F);

    EXPECT_EQ(refusalOf([&] { static_cast<void>(CollisionShape3D::Mesh::fromGltf(scaled, 0)); }), "The node 0 of the glTF file \"scaled-nodes.glb\" has no mesh to make a collision shape of.");
    EXPECT_EQ(refusalOf([&] { static_cast<void>(CollisionShape3D::Mesh::fromGltf(scaled, 2)); }), "The mesh of the node 2 of the glTF file \"scaled-nodes.glb\" draws no triangles, so it makes no triangle mesh. Make a convex hull of it instead.");
    EXPECT_EQ(refusalOf([&] { static_cast<void>(CollisionShape3D::ConvexHull::fromGltf(scaled, 7)); }), "The glTF file \"scaled-nodes.glb\" has no node 7.");
}

// A model that a negative scale mirrors collides where it draws, with the outside of its triangles still outside.
TEST_F(CollisionShape3DTest, MirrorsTheMeshOfAGltfNodeWithANegativeScale) {
    gltf::GltfDocument3D document = readGltf("primitive-modes.gltf");
    const CollisionShape3D::Mesh drawn = CollisionShape3D::Mesh::fromGltf(document, 0);
    const std::vector<math::Vec3> points = CollisionShape3D::ConvexHull::fromGltf(document, 0).points;
    document.nodes[0].scale.x *= -1.0F;
    const CollisionShape3D::Mesh mirrored = CollisionShape3D::Mesh::fromGltf(document, 0);
    ASSERT_EQ(mirrored.positions.size(), drawn.positions.size());
    for (std::size_t value = 0; value < drawn.positions.size(); ++value) {
        EXPECT_FLOAT_EQ(mirrored.positions[value], value % 3 == 0 ? -drawn.positions[value] : drawn.positions[value]);
    }

    const math::Vec3 front = normalOf(drawn, 0);
    EXPECT_GT(math::Vec3::dot(normalOf(mirrored, 0), math::Vec3{-front.x, front.y, front.z}), 0.99F);
    EXPECT_FLOAT_EQ(CollisionShape3D::ConvexHull::fromGltf(document, 0).points[1].x, -points[1].x);
}

// The node of the quad weighs its targets by 0.25 and 0.75, which raise a corner by 0.125 and stretch the right side by 0.375, and strips and fans join their vertices into triangles.
TEST_F(CollisionShape3DTest, MorphsAndJoinsTheTrianglesOfGltfMeshes) {
    const CollisionShape3D::Mesh quad = CollisionShape3D::Mesh::fromGltf(readGltf("morph.glb"), 0);
    const math::Box3D bounds = make(quad)->getBounds();
    EXPECT_NEAR(bounds.max.x, 1.375F, 1.0e-4F);
    EXPECT_NEAR(bounds.max.z, 0.125F, 1.0e-4F);

    const CollisionShape3D::Mesh modes = CollisionShape3D::Mesh::fromGltf(readGltf("primitive-modes.gltf"), 0);
    EXPECT_EQ(modes.indices.size(), 15U);
}

TEST_F(CollisionShape3DTest, BuildsSurfacesWithoutVolumeForStaticBodies) {
    const std::shared_ptr<const CollisionShape3D> mesh = make(floorMesh());
    EXPECT_FALSE(mesh->isSolid());
    EXPECT_EQ(mesh->getMass(), 0.0F);
    EXPECT_NEAR(mesh->getBounds().max.x, 5.0F, 1.0e-4F);

    const spatial3d::MeshBvh3D bvh(floorMesh().positions, floorMesh().indices);
    EXPECT_NEAR(make(CollisionShape3D::Mesh::fromBvh(bvh))->getBounds().min.z, -5.0F, 1.0e-4F);

    std::vector<float> heights(16, 0.0F);
    heights[5] = 2.0F;
    const std::shared_ptr<const CollisionShape3D> field = make(CollisionShape3D::HeightField{.heights = heights, .sampleCount = 4, .scale = {1.0F, 1.0F, 1.0F}, .holes = {15}});
    EXPECT_EQ(field->getKind(), CollisionShape3D::Kind::HeightField);
    EXPECT_FALSE(field->isSolid());
    EXPECT_NEAR(field->getBounds().max.y, 2.0F, 0.05F);

    const std::shared_ptr<const CollisionShape3D> plane = make(CollisionShape3D::Plane{.normal = {0.0F, 2.0F, 0.0F}, .distance = 1.0F, .halfExtent = 50.0F});
    EXPECT_FALSE(plane->isSolid());
    EXPECT_NEAR(plane->getBounds().max.x, 50.0F, 1.0e-3F);
}

TEST_F(CollisionShape3DTest, CombinesScalesAndOffsetsShapes) {
    const std::shared_ptr<const CollisionShape3D> box = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}});
    const std::shared_ptr<const CollisionShape3D> ball = make(CollisionShape3D::Sphere{.radius = 0.5F});
    const std::shared_ptr<const CollisionShape3D> compound = make(CollisionShape3D::StaticCompound{.children = {{.shape = box, .position = {-2.0F, 0.0F, 0.0F}}, {.shape = box, .position = {2.0F, 0.0F, 0.0F}}}});
    EXPECT_EQ(compound->getKind(), CollisionShape3D::Kind::StaticCompound);
    EXPECT_NEAR(compound->getMass(), 2.0F * box->getMass(), 0.5F);
    EXPECT_NEAR(compound->getBounds().max.x, 2.5F, 1.0e-4F);
    EXPECT_NEAR(compound->getCenterOfMass().x, 0.0F, 1.0e-4F);

    const std::shared_ptr<const CollisionShape3D> mutableCompound = make(CollisionShape3D::MutableCompound{.children = {{.shape = ball, .position = {0.0F, 1.0F, 0.0F}}}});
    EXPECT_EQ(mutableCompound->getKind(), CollisionShape3D::Kind::MutableCompound);
    EXPECT_NEAR(mutableCompound->getCenterOfMass().y, 1.0F, 1.0e-4F);

    const std::shared_ptr<const CollisionShape3D> scaled = make(CollisionShape3D::Scaled{.shape = box, .scale = {2.0F, 3.0F, 4.0F}});
    EXPECT_NEAR(scaled->getVolume(), 24.0F * box->getVolume(), 1.0e-2F);

    const std::shared_ptr<const CollisionShape3D> offset = make(CollisionShape3D::OffsetCenterOfMass{.shape = box, .offset = {0.0F, -0.4F, 0.0F}});
    EXPECT_NEAR(offset->getCenterOfMass().y, -0.4F, 1.0e-5F);
    EXPECT_NEAR(offset->getMass(), box->getMass(), 1.0e-2F);

    const std::shared_ptr<const CollisionShape3D> floor = make(floorMesh());
    EXPECT_FALSE(make(CollisionShape3D::StaticCompound{.children = {{.shape = box}, {.shape = floor, .position = {0.0F, -1.0F, 0.0F}}}})->isSolid());
}

// A drawing of a shape matches what collides only with the sizes and the convex radius that the physics resolved, such as the rounded edges of a small box.
TEST_F(CollisionShape3DTest, DescribesThePrimitivesWithTheSizesAndRoundingThePhysicsHolds) {
    const CollisionShape3D::Geometry sphere = make(CollisionShape3D::Sphere{.radius = 0.4F})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::Sphere>(sphere));
    EXPECT_NEAR(std::get<CollisionShape3D::Sphere>(sphere).radius, 0.4F, 1.0e-6F);

    const CollisionShape3D::Geometry box = make(CollisionShape3D::Box{.size = {2.0F, 1.0F, 0.5F}})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::Box>(box));
    EXPECT_NEAR(std::get<CollisionShape3D::Box>(box).size.x, 2.0F, 1.0e-5F);
    EXPECT_NEAR(std::get<CollisionShape3D::Box>(box).size.z, 0.5F, 1.0e-5F);
    EXPECT_NEAR(std::get<CollisionShape3D::Box>(box).convexRadius.value_or(-1.0F), CollisionShape3D::kDefaultConvexRadius, 1.0e-6F);

    const CollisionShape3D::Geometry tile = make(CollisionShape3D::Box{.size = {1.0F, 0.04F, 1.0F}})->getGeometry();
    EXPECT_NEAR(std::get<CollisionShape3D::Box>(tile).convexRadius.value_or(-1.0F), 0.02F, 1.0e-6F);

    const CollisionShape3D::Geometry capsule = make(CollisionShape3D::Capsule{.height = 1.8F, .radius = 0.3F})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::Capsule>(capsule));
    EXPECT_NEAR(std::get<CollisionShape3D::Capsule>(capsule).height, 1.8F, 1.0e-5F);
    EXPECT_NEAR(std::get<CollisionShape3D::Capsule>(capsule).radius, 0.3F, 1.0e-6F);

    const CollisionShape3D::Geometry taperedCapsule = make(CollisionShape3D::TaperedCapsule{.height = 2.0F, .topRadius = 0.2F, .bottomRadius = 0.4F})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::TaperedCapsule>(taperedCapsule));
    EXPECT_NEAR(std::get<CollisionShape3D::TaperedCapsule>(taperedCapsule).height, 2.0F, 1.0e-5F);
    EXPECT_NEAR(std::get<CollisionShape3D::TaperedCapsule>(taperedCapsule).topRadius, 0.2F, 1.0e-6F);
    EXPECT_NEAR(std::get<CollisionShape3D::TaperedCapsule>(taperedCapsule).bottomRadius, 0.4F, 1.0e-6F);

    const CollisionShape3D::Geometry cylinder = make(CollisionShape3D::Cylinder{.height = 0.06F, .radius = 0.5F})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::Cylinder>(cylinder));
    EXPECT_NEAR(std::get<CollisionShape3D::Cylinder>(cylinder).height, 0.06F, 1.0e-6F);
    EXPECT_NEAR(std::get<CollisionShape3D::Cylinder>(cylinder).radius, 0.5F, 1.0e-6F);
    EXPECT_NEAR(std::get<CollisionShape3D::Cylinder>(cylinder).convexRadius.value_or(-1.0F), 0.03F, 1.0e-6F);

    const CollisionShape3D::Geometry cone = make(CollisionShape3D::TaperedCylinder{.height = 1.0F, .topRadius = 0.0F, .bottomRadius = 0.5F, .convexRadius = 0.0F})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::TaperedCylinder>(cone));
    EXPECT_NEAR(std::get<CollisionShape3D::TaperedCylinder>(cone).height, 1.0F, 1.0e-5F);
    EXPECT_EQ(std::get<CollisionShape3D::TaperedCylinder>(cone).topRadius, 0.0F);
    EXPECT_NEAR(std::get<CollisionShape3D::TaperedCylinder>(cone).bottomRadius, 0.5F, 1.0e-6F);
    EXPECT_EQ(std::get<CollisionShape3D::TaperedCylinder>(cone).convexRadius.value_or(-1.0F), 0.0F);

    const CollisionShape3D::Geometry plane = make(CollisionShape3D::Plane{.normal = {0.0F, 2.0F, 0.0F}, .distance = 1.5F, .halfExtent = 40.0F})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::Plane>(plane));
    EXPECT_NEAR(std::get<CollisionShape3D::Plane>(plane).normal.y, 1.0F, 1.0e-6F);
    EXPECT_NEAR(std::get<CollisionShape3D::Plane>(plane).distance, 1.5F, 1.0e-6F);
    EXPECT_NEAR(std::get<CollisionShape3D::Plane>(plane).halfExtent, 40.0F, 1.0e-4F);
}

// A hull keeps the corners of its solid where they stand in its own space, whatever its center of mass, and leaves out the points inside it.
TEST_F(CollisionShape3DTest, DescribesHullsMeshesAndHeightFieldsInTheirOwnSpace) {
    std::vector<math::Vec3> points = box({1.0F, 2.0F, 1.0F});
    for (math::Vec3& point : points) {
        point.y += 3.0F;
    }
    points.push_back({0.0F, 3.0F, 0.0F});
    const CollisionShape3D::Geometry hull = make(CollisionShape3D::ConvexHull{.points = points, .convexRadius = 0.02F})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::ConvexHull>(hull));
    const CollisionShape3D::ConvexHull& corners = std::get<CollisionShape3D::ConvexHull>(hull);
    EXPECT_NEAR(corners.convexRadius, 0.02F, 1.0e-6F);
    ASSERT_EQ(corners.points.size(), 8U);
    for (const math::Vec3 corner : corners.points) {
        EXPECT_NEAR(std::abs(corner.x), 0.5F, 1.0e-4F);
        EXPECT_NEAR(std::abs(corner.y - 3.0F), 1.0F, 1.0e-4F);
    }

    const CollisionShape3D::Geometry mesh = make(floorMesh())->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::Mesh>(mesh));
    EXPECT_EQ(std::get<CollisionShape3D::Mesh>(mesh).positions.size(), 18U);
    EXPECT_TRUE(std::get<CollisionShape3D::Mesh>(mesh).indices.empty());

    // The physics keeps the grid in blocks of two samples on a side and its heights in steps, so a grid of three would come back as one of four with heights off by millimeters.
    const std::vector<float> heights{0.0F, 0.5F, 1.0F, 0.0F, 2.0F, 0.0F, 0.0F, 0.0F, 0.0F};
    const CollisionShape3D::Geometry field = make(CollisionShape3D::HeightField{.heights = heights, .sampleCount = 3, .scale = {2.0F, 1.5F, 3.0F}, .offset = {-1.0F, 0.5F, 4.0F}, .holes = {8}})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::HeightField>(field));
    const CollisionShape3D::HeightField& grid = std::get<CollisionShape3D::HeightField>(field);
    EXPECT_EQ(grid.sampleCount, 3);
    EXPECT_EQ(grid.heights, heights);
    EXPECT_EQ(grid.scale, (math::Vec3{2.0F, 1.5F, 3.0F}));
    EXPECT_EQ(grid.offset, (math::Vec3{-1.0F, 0.5F, 4.0F}));
    EXPECT_EQ(grid.holes, std::vector<std::uint32_t>{8});
}

// The children of a compound come back where they stand in the space of the compound, although the physics keeps them around its center of mass, and every decorated shape hands the shape it was made from.
TEST_F(CollisionShape3DTest, DescribesCompoundsScalesAndOffsetsWithTheirParts) {
    const std::shared_ptr<const CollisionShape3D> box = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}});
    const std::shared_ptr<const CollisionShape3D> cone = make(CollisionShape3D::TaperedCylinder{.height = 1.0F, .topRadius = 0.0F, .bottomRadius = 0.5F});
    const math::Quat turn = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kPi * 0.5F);
    const CollisionShape3D::Geometry compound = make(CollisionShape3D::StaticCompound{.children = {{.shape = box, .position = {0.0F, 0.5F, 0.0F}}, {.shape = cone, .position = {3.0F, 1.0F, 0.0F}, .rotation = turn}}})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::StaticCompound>(compound));
    const std::vector<CollisionShape3D::Child>& children = std::get<CollisionShape3D::StaticCompound>(compound).children;
    ASSERT_EQ(children.size(), 2U);
    ASSERT_TRUE(children[0].shape);
    ASSERT_TRUE(children[1].shape);
    EXPECT_EQ(children[0].shape, box);
    EXPECT_NEAR(children[0].position.y, 0.5F, 1.0e-4F);
    EXPECT_EQ(children[1].shape->getKind(), CollisionShape3D::Kind::TaperedCylinder);
    EXPECT_NEAR(children[1].position.x, 3.0F, 1.0e-4F);
    EXPECT_NEAR(children[1].position.y, 1.0F, 1.0e-4F);
    EXPECT_NEAR(std::abs(math::Quat::dot(children[1].rotation, turn)), 1.0F, 1.0e-4F);
    EXPECT_NEAR(std::get<CollisionShape3D::TaperedCylinder>(children[1].shape->getGeometry()).bottomRadius, 0.5F, 1.0e-6F);

    // The physics holds a compound of one child as the child alone, turned and moved where it stands, and the compound still gives that child back.
    const CollisionShape3D::Geometry alone = make(CollisionShape3D::StaticCompound{.children = {{.shape = box}}})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::StaticCompound>(alone));
    ASSERT_EQ(std::get<CollisionShape3D::StaticCompound>(alone).children.size(), 1U);
    EXPECT_EQ(std::get<CollisionShape3D::StaticCompound>(alone).children[0].shape, box);
    const CollisionShape3D::Geometry moved = make(CollisionShape3D::StaticCompound{.children = {{.shape = cone, .position = {0.0F, 0.9F, 0.0F}, .rotation = turn}}})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::StaticCompound>(moved));
    ASSERT_EQ(std::get<CollisionShape3D::StaticCompound>(moved).children.size(), 1U);
    EXPECT_EQ(std::get<CollisionShape3D::StaticCompound>(moved).children[0].shape, cone);
    EXPECT_EQ(std::get<CollisionShape3D::StaticCompound>(moved).children[0].position, (math::Vec3{0.0F, 0.9F, 0.0F}));

    const CollisionShape3D::Geometry kept = make(CollisionShape3D::MutableCompound{.children = {{.shape = box, .position = {1.0F, 0.0F, 0.0F}}}})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::MutableCompound>(kept));
    ASSERT_EQ(std::get<CollisionShape3D::MutableCompound>(kept).children.size(), 1U);
    EXPECT_NEAR(std::get<CollisionShape3D::MutableCompound>(kept).children[0].position.x, 1.0F, 1.0e-4F);

    const CollisionShape3D::Geometry scaled = make(CollisionShape3D::Scaled{.shape = box, .scale = {2.0F, 3.0F, 4.0F}})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::Scaled>(scaled));
    ASSERT_TRUE(std::get<CollisionShape3D::Scaled>(scaled).shape);
    EXPECT_EQ(std::get<CollisionShape3D::Scaled>(scaled).shape->getKind(), CollisionShape3D::Kind::Box);
    EXPECT_NEAR(std::get<CollisionShape3D::Scaled>(scaled).scale.z, 4.0F, 1.0e-6F);

    const CollisionShape3D::Geometry offset = make(CollisionShape3D::OffsetCenterOfMass{.shape = cone, .offset = {0.0F, -0.4F, 0.0F}})->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::OffsetCenterOfMass>(offset));
    ASSERT_TRUE(std::get<CollisionShape3D::OffsetCenterOfMass>(offset).shape);
    EXPECT_EQ(std::get<CollisionShape3D::OffsetCenterOfMass>(offset).shape->getKind(), CollisionShape3D::Kind::TaperedCylinder);
    EXPECT_NEAR(std::get<CollisionShape3D::OffsetCenterOfMass>(offset).offset.y, -0.4F, 1.0e-6F);
}

TEST_F(CollisionShape3DTest, RefusesShapesThatHoldNoSolidWithASentence) {
    EXPECT_EQ(refusal(CollisionShape3D::Sphere{.radius = 0.0F}), "The radius of a sphere must be a finite number above zero.");
    EXPECT_EQ(refusal(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}, .convexRadius = 0.6F}), "The convex radius of a box must be from 0 to 0.5, half of its smallest size.");
    EXPECT_EQ(refusal(CollisionShape3D::Capsule{.height = 1.0F, .radius = 0.5F}), "The height of a capsule, from the bottom of one cap to the top of the other, must be more than twice its radius. Make a sphere for a shorter one.");
    EXPECT_EQ(refusal(CollisionShape3D::TaperedCapsule{.height = 1.0F, .topRadius = 0.05F, .bottomRadius = 0.5F}), "The caps of a tapered capsule must not hold each other. Make it taller than the sum of its radii plus their difference, or make a sphere.");
    EXPECT_EQ(refusal(CollisionShape3D::ConvexHull{.points = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 1.0F}, {0.5F, 0.0F, 0.5F}}}), "The points of a convex hull lie too close to one plane or one line to hold a volume that the physics builds. Spread them along every axis by at least a millimeter and a thousandth of the length of the hull.");
    EXPECT_EQ(refusal(CollisionShape3D::ConvexHull{.points = {{0.0F, 0.0F, 0.0F}}}), "A convex hull needs from 4 to 65536 points.");
}

TEST_F(CollisionShape3DTest, RefusesHullsTooThinForThePhysicsToBuild) {
    const std::string sentence = "The points of a convex hull lie too close to one plane or one line to hold a volume that the physics builds. Spread them along every axis by at least a millimeter and a thousandth of the length of the hull.";

    // Inputs of the shape fuzzer that trapped the hull builder of the physics, which lost a point between the faces or made a face without area: points a kilometer apart that spread a few centimeters across, and points five meters apart that spread less than a millimeter across.
    const std::vector<std::uint8_t> sliver{0x00, 0x64, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0x25, 0xD9, 0x00, 0x08, 0x03, 0xB5, 0xB5, 0xB5, 0xBD, 0xBD, 0xBD, 0xB4, 0xBD, 0xBD, 0xBD, 0xBD, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x45, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x3A, 0x08, 0x00, 0x03, 0x00, 0xFF, 0xB5, 0x00, 0x03, 0xB5, 0xB5, 0xFF, 0xFF, 0xB5, 0x22, 0xB9};
    const std::vector<std::uint8_t> thinnerThanAMillimeter{0x45, 0xDD, 0x46, 0xFF, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x32, 0x30, 0x7E, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x34, 0x39, 0x39, 0x39, 0x35, 0x30, 0x30, 0x30, 0x30, 0x30, 0x49};
    EXPECT_EQ(test::PhysicsShapeInputs::build(sliver), sentence);
    EXPECT_EQ(test::PhysicsShapeInputs::build(thinnerThanAMillimeter), sentence);

    // A plate of one meter builds two millimeters thick and not half a millimeter thick, and a plank of ten meters builds two centimeters thick and not four millimeters thick.
    EXPECT_EQ(refusal(CollisionShape3D::ConvexHull{.points = box({1.0F, 1.0F, 2.0e-3F})}), "");
    EXPECT_EQ(refusal(CollisionShape3D::ConvexHull{.points = box({1.0F, 1.0F, 0.5e-3F})}), sentence);
    EXPECT_EQ(refusal(CollisionShape3D::ConvexHull{.points = box({10.0F, 0.1F, 0.02F})}), "");
    EXPECT_EQ(refusal(CollisionShape3D::ConvexHull{.points = box({10.0F, 0.1F, 0.004F})}), sentence);
}

TEST_F(CollisionShape3DTest, BuildsHullsUpToAKilometerOfTheirOriginAndRefusesFartherPoints) {
    const std::string sentence = "The points of a convex hull lie within 1000 meters of its origin along each axis. Place the points around the origin of the hull and move its body instead.";

    // Inputs of the shape fuzzer that trapped the hull builder of the physics: points billions of meters out beside points at the origin, and a hull of points almost a kilometer out whose tolerance once fell within the precision of its points.
    const std::vector<std::uint8_t> lostPoint{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xDF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xDF, 0x00, 0x00, 0x00, 0x00, 0x46, 0x44, 0x00, 0x46, 0x08, 0x00, 0x46, 0x00, 0x68, 0x00, 0x1E, 0x46, 0x46, 0x46, 0x3F, 0x46, 0x08, 0x00, 0x46, 0x00, 0x46, 0x3F, 0x46, 0x46, 0x46, 0x46, 0x46, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0xCE, 0x40, 0xCE, 0xCE, 0xCE, 0x46, 0x46, 0x46, 0x03};
    const std::vector<std::uint8_t> faceWithoutArea{0x00, 0xE3, 0x01, 0x00, 0x4F, 0xFF, 0xFF, 0xCF, 0x4F, 0x4F, 0x4F, 0x4F, 0x4F, 0x4F, 0xB7, 0xB9, 0xB9, 0xBD, 0x8E, 0x46, 0x0A, 0x00, 0x8E, 0x46, 0x46, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03};
    const std::vector<std::uint8_t> kilometerWide{0x06, 0x0F, 0x44, 0x44, 0x1B, 0x00, 0x00, 0x00, 0x44, 0x44, 0x8B, 0x44, 0x44, 0x01, 0x00, 0x00, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x04, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0xBB, 0x00, 0x06, 0x38, 0x31, 0x44, 0x44, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x00, 0x1A, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x06, 0x3B, 0x3B, 0x3B, 0xC8, 0x0A, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x3B, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0xC4, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44};
    EXPECT_EQ(test::PhysicsShapeInputs::build(lostPoint), sentence);
    EXPECT_EQ(test::PhysicsShapeInputs::build(faceWithoutArea), sentence);
    EXPECT_EQ(test::PhysicsShapeInputs::build(kilometerWide), std::nullopt);

    std::vector<math::Vec3> corners = box({2.0F * CollisionShape3D::kMaxHullCoordinate, 2.0F * CollisionShape3D::kMaxHullCoordinate, 2.0F * CollisionShape3D::kMaxHullCoordinate});
    EXPECT_EQ(refusal(CollisionShape3D::ConvexHull{.points = corners}), "");

    corners.back().z = std::nextafter(CollisionShape3D::kMaxHullCoordinate, 2.0F * CollisionShape3D::kMaxHullCoordinate);
    EXPECT_EQ(refusal(CollisionShape3D::ConvexHull{.points = corners}), sentence);
}

TEST_F(CollisionShape3DTest, RefusesMalformedMeshesWithASentence) {
    EXPECT_EQ(refusal(CollisionShape3D::Mesh{.positions = {0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F}, .indices = {0, 1, 3}}), "A triangle of a triangle mesh names the vertex 3, and the mesh has 3 vertices.");
    EXPECT_EQ(refusal(CollisionShape3D::Mesh{.positions = {0.0F, 0.0F}}), "A triangle mesh takes three numbers for each vertex, for up to 16777216 vertices.");
    EXPECT_EQ(refusal(CollisionShape3D::Mesh{.positions = {0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F}}), "A triangle mesh needs at least one triangle with an area, and every triangle of this one has its corners on one line.");
    EXPECT_EQ(refusal(CollisionShape3D::Mesh{.positions = {0.0F, NAN, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F}}), "The positions of a triangle mesh must be finite numbers.");
    EXPECT_EQ(refusal(CollisionShape3D::Mesh{}), "A triangle mesh needs at least one triangle, with three vertices for each triangle.");
}

TEST_F(CollisionShape3DTest, RefusesHeightFieldsWhoseHeightsDoNotFillTheirGrid) {
    EXPECT_EQ(refusal(CollisionShape3D::HeightField{.heights = std::vector<float>(15, 0.0F), .sampleCount = 4}), "A heightfield of 4 samples on each side needs 16 heights, and it has 15.");
    EXPECT_EQ(refusal(CollisionShape3D::HeightField{.heights = std::vector<float>(4, 0.0F), .sampleCount = 2}), "A heightfield needs from 3 to 4096 samples on each side.");
    EXPECT_EQ(refusal(CollisionShape3D::HeightField{.heights = std::vector<float>(9, 0.0F), .sampleCount = 3, .holes = {9}}), "A hole of a heightfield names the sample 9, and the heightfield has 9 samples.");
    EXPECT_EQ(refusal(CollisionShape3D::HeightField{.heights = std::vector<float>(9, 0.0F), .sampleCount = 3, .scale = {1.0F, 0.0F, 1.0F}}), "The scale of a heightfield along y must be a finite number above zero.");
}

TEST_F(CollisionShape3DTest, RefusesCompoundsAndScalesThatDoNotSuitTheirShapes) {
    const std::shared_ptr<const CollisionShape3D> ball = make(CollisionShape3D::Sphere{.radius = 0.5F});
    const std::shared_ptr<const CollisionShape3D> plane = make(CollisionShape3D::Plane{});
    EXPECT_EQ(refusal(CollisionShape3D::StaticCompound{}), "A static compound needs at least one child.");
    EXPECT_EQ(refusal(CollisionShape3D::StaticCompound{.children = {{.shape = plane}}}), "A plane stands alone and is never the child of a static compound. Give the plane a body of its own.");
    EXPECT_EQ(refusal(CollisionShape3D::StaticCompound{.children = {{.shape = ball, .rotation = {0.0F, 0.0F, 0.0F, 2.0F}}}}), "The rotation of a child of a static compound must be a rotation, a quaternion of length one.");
    EXPECT_EQ(refusal(CollisionShape3D::Scaled{.shape = ball, .scale = {1.0F, 2.0F, 1.0F}}), "The scale does not suit the shape it scales. Spheres and capsules take the same scale on every axis, cylinders the same scale on x and z, and the children of a compound the scales their own shapes take.");
    EXPECT_EQ(refusal(CollisionShape3D::Scaled{.shape = ball, .scale = {1.0F, 0.0F, 1.0F}}), "The scale of a scaled shape must not be zero on any axis.");

    const OtherBackend other;
    const CollisionShape3D::Settings foreign{.geometry = CollisionShape3D::Scaled{.shape = ball, .scale = {2.0F, 2.0F, 2.0F}}};
    try {
        static_cast<void>(other.createShape(foreign));
        FAIL() << "A shape of another backend joined a shape.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The shape of a scaled shape was made by the 3D physics backend \"jolt\", and a shape takes only shapes of its own backend \"other\".");
    }
}

} // namespace haylen::physics3d
