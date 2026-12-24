#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/physics/GltfPhysics3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/io/Package.hpp"
#include "model/ModelTool.hpp"
#include "support/GltfFiles.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::tools::model {

// Bakes a model whose one collider is the triangle mesh of three boxes of one meter apart, in a body that moves, which the physics only takes as convex hulls.
class CollisionBakerTest : public ::testing::Test {
  protected:
    CollisionBakerTest() {
        app.write("haylen.json", R"({"name": "Bake Test", "identifier": "com.haylen.app.bake"})");
        writeModel("models/boxes.glb", true);
        writeModel("models/still.glb", false);
    }

    // Writes the three boxes as one mesh of a node, which moves by itself when `moving` is set.
    void writeModel(const std::string& path, bool moving) const {
        std::vector<float> positions;
        std::vector<std::uint16_t> indices;
        for (const float center : {-1.5F, 0.0F, 1.5F}) {
            const auto base = static_cast<std::uint16_t>(positions.size() / 3);
            for (int corner = 0; corner < 8; ++corner) {
                positions.insert(positions.end(), {center + ((corner & 1) != 0 ? 0.5F : -0.5F), (corner & 2) != 0 ? 0.5F : -0.5F, (corner & 4) != 0 ? 0.5F : -0.5F});
            }

            for (const std::uint16_t corner : kBoxTriangles) {
                indices.push_back(static_cast<std::uint16_t>(base + corner));
            }
        }

        test::GltfFiles::File file;
        const std::uint32_t positionsAt = test::GltfFiles::append(file.binary, positions);
        const std::uint32_t indicesAt = test::GltfFiles::append(file.binary, indices);
        haylen::core::Json physics = {{"collider", {{"geometry", {{"mesh", 0}}}}}};
        if (moving) {
            physics["motion"] = haylen::core::Json::object();
        }

        file.document = {
            {"asset", {{"version", "2.0"}}}, {"extensionsUsed", {"KHR_physics_rigid_bodies"}}, {"buffers", {{{"byteLength", file.binary.size()}}}}, {"bufferViews", {{{"buffer", 0}, {"byteOffset", positionsAt}, {"byteLength", positions.size() * 4}}, {{"buffer", 0}, {"byteOffset", indicesAt}, {"byteLength", indices.size() * 2}}}}, {"accessors", {{{"bufferView", 0}, {"componentType", 5126}, {"count", positions.size() / 3}, {"type", "VEC3"}, {"min", {-2.0, -0.5, -0.5}}, {"max", {2.0, 0.5, 0.5}}}, {{"bufferView", 1}, {"componentType", 5123}, {"count", indices.size()}, {"type", "SCALAR"}}}}, {"meshes", {{{"name", "Boxes"}, {"primitives", {{{"attributes", {{"POSITION", 0}}}, {"indices", 1}}}}}}}, {"nodes", {{{"name", "Boxes"}, {"mesh", 0}, {"extensions", {{"KHR_physics_rigid_bodies", physics}}}}}}, {"scenes", {{{"nodes", {0}}}}},
        };
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
        app.write("content/" + path, std::string(glb.begin(), glb.end()));
    }

    int run(const std::vector<std::string>& arguments) {
        output.str("");
        errors.str("");
        return ModelTool(output, errors).run(arguments);
    }

    // The edge of a voxel of 100000 voxels in the box of 4 by 1 by 1 meters around the three boxes, about 3.4 centimeters, within which the faces of the hulls lie.
    static constexpr double kVoxel = 0.034;

    // The twelve triangles of a box of eight corners, numbered by their bits along x, y and z, which face out.
    static constexpr std::array<std::uint16_t, 36> kBoxTriangles{0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};

    test::TemporaryDirectory app;
    std::ostringstream output;
    std::ostringstream errors;
};

// V-HACD splits the space of the mesh by planes through the middle of its regions until each region is close enough to its hull, then joins the hulls down to the most hulls it may make, so the number of hulls depends on where the planes fall. What holds is the shape: every hull lies inside one box, since none spans a gap between them, and the hulls hold the volume of the three boxes within one layer of voxels on a face of each box, where a plane of V-HACD cut a box.
TEST_F(CollisionBakerTest, SplitsTheMeshOfAMovingColliderIntoHullsThatTheFileKeeps) {
    const std::string folder = app.getPath().generic_string();
    ASSERT_EQ(run({"collision", "--app", folder, "--model", "models/boxes.glb", "--max-hulls", "8", "--resolution", "100000"}), 0) << errors.str();

    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*package, "models/boxes.glb");
    const std::size_t hulls = document.nodes[0].children.size();
    ASSERT_GE(hulls, 3U);
    ASSERT_LE(hulls, 8U);
    EXPECT_EQ(output.str(), "Split the collider of the node 0 into " + std::to_string(hulls) + " convex hulls.\nWrote the hulls into \"models/boxes.glb\".\n");
    EXPECT_FALSE(document.nodes[0].extensions.at("KHR_physics_rigid_bodies").contains("collider"));
    for (const std::size_t child : document.nodes[0].children) {
        const haylen::core::Json& geometry = document.nodes[child].extensions.at("KHR_physics_rigid_bodies").at("collider").at("geometry");
        EXPECT_TRUE(geometry.at("convexHull"));
        const gltf::GltfAccessor3D& points = document.accessors[document.meshes[geometry.at("mesh").get<std::size_t>()].primitives[0].findAttribute("POSITION").value()];
        const double center = std::round(points.max[0] / 1.5) * 1.5;
        EXPECT_GE(points.min[0], center - 0.5 - kVoxel) << "A hull spans the gap before the box at " << center << ".";
        EXPECT_LE(points.max[0], center + 0.5 + kVoxel) << "A hull spans the gap after the box at " << center << ".";
    }

    physics3d::jolt::Backend3D backend;
    physics3d::PhysicsWorld3D world({}, backend);
    physics3d::GltfPhysics3D physics(world, document, {});
    ASSERT_TRUE(physics.findBody(0));
    EXPECT_EQ(physics.findBody(0)->getType(), physics3d::Body3D::Type::Dynamic);
    EXPECT_NEAR(physics.findBody(0)->getShape()->getVolume(), 3.0, 3.0 * kVoxel);
}

TEST_F(CollisionBakerTest, RefusesAFileWithoutAColliderToBakeAndKeepsIt) {
    const std::string folder = app.getPath().generic_string();
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
    const std::vector<std::uint8_t> before = package->readAsset("models/still.glb");
    EXPECT_EQ(run({"collision", "--app", folder, "--model", "models/still.glb"}), 1);
    EXPECT_EQ(errors.str(), "Error: The glTF file \"models/still.glb\" has no collider of a triangle mesh in a body that moves by itself, so it has nothing to bake.\n");
    EXPECT_EQ(package->readAsset("models/still.glb"), before);
}

} // namespace haylen::tools::model
