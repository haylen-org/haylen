#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/physics/Fracture3D.hpp"
#include "haylen/io/Package.hpp"
#include "model/ModelTool.hpp"
#include "support/GltfFiles.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::tools::model {

// Bakes the pieces of a node whose mesh is a box of two by one by one meters with a material.
class FractureBakerTest : public ::testing::Test {
  protected:
    FractureBakerTest() {
        app.write("haylen.json", R"({"name": "Fracture Test", "identifier": "com.haylen.app.fracture"})");
        std::vector<float> positions;
        for (int corner = 0; corner < 8; ++corner) {
            positions.insert(positions.end(), {(corner & 1) != 0 ? 1.0F : -1.0F, (corner & 2) != 0 ? 0.5F : -0.5F, (corner & 4) != 0 ? 0.5F : -0.5F});
        }

        const std::vector<std::uint16_t> indices(kBoxTriangles.begin(), kBoxTriangles.end());
        const std::uint32_t positionsAt = test::GltfFiles::append(file.binary, positions);
        const std::uint32_t indicesAt = test::GltfFiles::append(file.binary, indices);
        file.document = {
            {"asset", {{"version", "2.0"}}}, {"buffers", {{{"byteLength", file.binary.size()}}}}, {"bufferViews", {{{"buffer", 0}, {"byteOffset", positionsAt}, {"byteLength", positions.size() * 4}}, {{"buffer", 0}, {"byteOffset", indicesAt}, {"byteLength", indices.size() * 2}}}}, {"accessors", {{{"bufferView", 0}, {"componentType", 5126}, {"count", 8}, {"type", "VEC3"}, {"min", {-1.0, -0.5, -0.5}}, {"max", {1.0, 0.5, 0.5}}}, {{"bufferView", 1}, {"componentType", 5123}, {"count", indices.size()}, {"type", "SCALAR"}}}}, {"materials", {{{"name", "Stone"}}}}, {"meshes", {{{"name", "Slab"}, {"primitives", {{{"attributes", {{"POSITION", 0}}}, {"indices", 1}, {"material", 0}}}}}}}, {"nodes", {{{"name", "Slab"}, {"mesh", 0}}, {{"name", "Empty"}}}}, {"scenes", {{{"nodes", {0, 1}}}}}, {"scene", 0},
        };
        writeModel("models/slab.glb");
    }

    void writeModel(const std::string& path) const {
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
        app.write("content/" + path, std::string(glb.begin(), glb.end()));
    }

    int run(const std::vector<std::string>& arguments) {
        output.str("");
        errors.str("");
        return ModelTool(output, errors).run(arguments);
    }

    static constexpr std::array<std::uint16_t, 36> kBoxTriangles{0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};

    test::TemporaryDirectory app;
    test::GltfFiles::File file;
    std::ostringstream output;
    std::ostringstream errors;
};

TEST_F(FractureBakerTest, WritesThePiecesOfANodeIntoASceneOfTheirOwnThatTheRuntimeReads) {
    const std::string folder = app.getPath().generic_string();
    ASSERT_EQ(run({"fracture", "--app", folder, "--model", "models/slab.glb", "--node", "Slab", "--pieces", "6", "--seed", "4"}), 0) << errors.str();

    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*package, "models/slab.glb");
    ASSERT_EQ(document.scenes.size(), 2U);
    const gltf::GltfScene3D& pieces = document.scenes[1];
    EXPECT_EQ(pieces.name, "Slab pieces");
    EXPECT_EQ(pieces.extras.at("fracture").at("node"), 0);
    EXPECT_EQ(output.str(), "Split the node 0 into " + std::to_string(pieces.nodes.size()) + " pieces.\nWrote the pieces into \"models/slab.glb\".\n");
    ASSERT_GE(pieces.nodes.size(), 3U);
    for (const std::size_t root : pieces.nodes) {
        const gltf::GltfMesh3D& mesh = document.meshes[*document.nodes[root].mesh];
        EXPECT_EQ(mesh.primitives.front().material, 0U);
        EXPECT_TRUE(mesh.primitives.front().findAttribute("NORMAL").has_value());
    }

    const physics3d::jolt::Backend3D backend;
    float volume = 0.0F;
    for (const physics3d::Fracture3D::Piece& piece : physics3d::Fracture3D::piecesFromGltf(backend, document, 0)) {
        volume += piece.shape->getVolume();
    }

    EXPECT_NEAR(volume, 2.0F, 0.05F);
}

// Every reader shows the root nodes of a file without scenes, and the scene of the pieces must not take their place.
TEST_F(FractureBakerTest, KeepsShowingAModelWhoseFileHoldsNoScenes) {
    file.document.erase("scenes");
    file.document.erase("scene");
    writeModel("models/plain.glb");
    ASSERT_EQ(run({"fracture", "--app", app.getPath().generic_string(), "--model", "models/plain.glb", "--output", "broken/plain.glb", "--node", "Slab"}), 0) << errors.str();

    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*package, "broken/plain.glb");
    ASSERT_EQ(document.scenes.size(), 2U);
    EXPECT_EQ(document.scenes[document.scene.value_or(0)].nodes, (std::vector<std::size_t>{0, 1}));
    EXPECT_EQ(document.scenes[1].name, "Slab pieces");
}

TEST_F(FractureBakerTest, RefusesNodesItCannotSplitAndFilesThatHoldTheirPieces) {
    const std::string folder = app.getPath().generic_string();
    EXPECT_EQ(run({"fracture", "--app", folder, "--model", "models/slab.glb", "--node", "Rock"}), 1);
    EXPECT_EQ(errors.str(), "Error: The model \"models/slab.glb\" has no node named \"Rock\".\n");
    EXPECT_EQ(run({"fracture", "--app", folder, "--model", "models/slab.glb", "--node", "Empty"}), 1);
    EXPECT_EQ(errors.str(), "Error: The node \"Empty\" of the glTF file \"models/slab.glb\" has no mesh to break into pieces.\n");
    ASSERT_EQ(run({"fracture", "--app", folder, "--model", "models/slab.glb", "--node", "Slab"}), 0) << errors.str();
    EXPECT_EQ(run({"fracture", "--app", folder, "--model", "models/slab.glb", "--node", "Slab"}), 1);
    EXPECT_EQ(errors.str(), "Error: The glTF file \"models/slab.glb\" already holds the pieces of the node \"Slab\". Bake the file as it was before its pieces.\n");

    // Two triangles of one face of the box are a sheet without a thickness.
    file.document["accessors"][1]["count"] = 6;
    file.document["meshes"][0]["primitives"][0]["attributes"]["POSITION"] = file.document["accessors"].size();
    core::Json corners = file.document["accessors"][0];
    corners["count"] = 4;
    corners["max"] = {1.0, 0.5, -0.5};
    file.document["accessors"].push_back(corners);
    writeModel("models/sheet.glb");
    EXPECT_EQ(run({"fracture", "--app", folder, "--model", "models/sheet.glb", "--node", "Slab"}), 1);
    EXPECT_TRUE(errors.str().starts_with("Error: The mesh of the node \"Slab\" of the glTF file \"models/sheet.glb\" does not split into pieces, which fill its volume, and a flat mesh has none: ")) << errors.str();
}

} // namespace haylen::tools::model
