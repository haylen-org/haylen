#include <gtest/gtest.h>

#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "3d/graphics/GltfMeshReader3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/io/Package.hpp"
#include "model/ModelTool.hpp"
#include "support/GltfFiles.hpp"
#include "support/MeshChecks3D.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::tools::model {

// Combines the nodes of a house: a wall of 4 by 3 by 0.5 meters that two nodes show, and a door of 1 by 2 by 1 meters that a turned node places in the middle of the first of them.
class BooleanBakerTest : public ::testing::Test {
  protected:
    BooleanBakerTest() {
        app.write("haylen.json", R"({"name": "Boolean Test", "identifier": "com.haylen.app.boolean"})");
        test::GltfFiles::File file;
        file.document = {{"asset", {{"version", "2.0"}}}, {"materials", {{{"name", "Paint"}}, {{"name", "Brick"}}}}, {"meshes", core::Json::array()}, {"bufferViews", core::Json::array()}, {"accessors", core::Json::array()}};
        addBox(file, "Wall", {4.0F, 3.0F, 0.5F}, 0);
        addBox(file, "Door", {1.0F, 1.0F, 2.0F}, 1);
        file.document["nodes"] = {
            {{"name", "House"}, {"translation", {10, 0, 0}}, {"children", {1, 2}}}, {{"name", "Wall"}, {"mesh", 0}, {"translation", {0, 1, 0}}}, {{"name", "Door"}, {"mesh", 1}, {"translation", {0, 1, 0}}, {"rotation", {0.70710678, 0, 0, 0.70710678}}}, {{"name", "Other wall"}, {"mesh", 0}}, {{"name", "Far"}, {"mesh", 1}, {"translation", {90, 0, 0}}}, {{"name", "Empty"}}, {{"name", "Post"}}, {{"name", "Post"}},
        };
        file.document["scenes"] = {{{"nodes", {0, 3, 4, 5}}}};
        file.document["buffers"] = {{{"byteLength", file.binary.size()}}};
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
        app.write("content/models/house.glb", std::string(glb.begin(), glb.end()));
    }

    static void addBox(test::GltfFiles::File& file, const std::string& name, math::Vec3 size, std::size_t material) {
        const graphics3d::MeshData3D box = graphics3d::Primitives3D::box({.size = size});
        std::vector<float> positions;
        std::vector<float> normals;
        for (const std::uint32_t vertex : box.indices) {
            positions.insert(positions.end(), {box.positions[vertex].x, box.positions[vertex].y, box.positions[vertex].z});
            normals.insert(normals.end(), {box.normals[vertex].x, box.normals[vertex].y, box.normals[vertex].z});
        }

        const std::size_t positionsAt = test::GltfFiles::addAccessor(file, positions, "VEC3", box.indices.size());
        const std::size_t normalsAt = test::GltfFiles::addAccessor(file, normals, "VEC3", box.indices.size());
        file.document["accessors"][positionsAt]["min"] = {size.x * -0.5F, size.y * -0.5F, size.z * -0.5F};
        file.document["accessors"][positionsAt]["max"] = {size.x * 0.5F, size.y * 0.5F, size.z * 0.5F};
        file.document["meshes"].push_back({{"name", name}, {"primitives", {{{"attributes", {{"POSITION", positionsAt}, {"NORMAL", normalsAt}}}, {"material", material}}}}});
    }

    int bake(const std::vector<std::string>& options) {
        output.str("");
        errors.str("");
        std::vector<std::string> arguments{"boolean", "--app", app.getPath().generic_string(), "--model", "models/house.glb"};
        arguments.insert(arguments.end(), options.begin(), options.end());
        return ModelTool(output, errors).run(arguments);
    }

    test::TemporaryDirectory app;
    std::ostringstream output;
    std::ostringstream errors;
};

// The hole keeps the brick of the door, only the wall that was named changes, and the door no longer stands in it.
TEST_F(BooleanBakerTest, CutsADoorIntoTheWallThatTakesTheResult) {
    ASSERT_EQ(bake({"--node", "Wall", "--with", "Door", "--operation", "subtract", "--output", "models/open.glb"}), 0) << errors.str();

    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*package, "models/open.glb");
    ASSERT_TRUE(document.nodes[1].mesh.has_value());
    EXPECT_NE(document.nodes[1].mesh, document.nodes[3].mesh);
    EXPECT_FALSE(document.nodes[2].mesh.has_value());

    const graphics3d::MeshData3D wall = graphics3d::GltfMeshReader3D::read(document, *document.nodes[1].mesh, 0, {}).mesh.data;
    EXPECT_NEAR(test::MeshChecks3D::getVolume(wall), 5.0F, 1e-3F);
    EXPECT_TRUE(test::MeshChecks3D::isClosed(wall));
    EXPECT_NEAR(test::MeshChecks3D::getVolume(graphics3d::GltfMeshReader3D::read(document, *document.nodes[3].mesh, 0, {}).mesh.data), 6.0F, 1e-3F);

    const std::vector<gltf::GltfMesh3D::Primitive>& primitives = document.meshes[*document.nodes[1].mesh].primitives;
    ASSERT_EQ(primitives.size(), 2U);
    EXPECT_EQ(primitives[0].material, 0U);
    EXPECT_EQ(primitives[1].material, 1U);
}

TEST_F(BooleanBakerTest, NamesTheNodesThatDoNotCombine) {
    EXPECT_EQ(bake({"--node", "Roof", "--with", "Door"}), 1);
    EXPECT_EQ(errors.str(), "Error: The model \"models/house.glb\" has no node named \"Roof\".\n");
    EXPECT_EQ(bake({"--node", "Wall", "--with", "Post"}), 1);
    EXPECT_EQ(errors.str(), "Error: The model \"models/house.glb\" has 2 nodes named \"Post\", so the name tells none of them. Rename the node in the source of the model, so no other node has its name.\n");
    EXPECT_EQ(bake({"--node", "Wall", "--with", "Empty"}), 1);
    EXPECT_EQ(errors.str(), "Error: The node \"Empty\" of the glTF file \"models/house.glb\" cannot combine with another, since it has no mesh.\n");
    EXPECT_EQ(bake({"--node", "Wall", "--with", "Far", "--operation", "intersect"}), 1);
    EXPECT_EQ(errors.str(), "Error: The nodes \"Wall\" and \"Far\" of the glTF file \"models/house.glb\" do not combine. Nothing is left of them. Name another operation, or move one of them.\n");
}

} // namespace haylen::tools::model
