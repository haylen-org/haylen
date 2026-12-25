#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/PointOctree3D.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/ModelTool.hpp"
#include "support/GltfFiles.hpp"
#include "support/SpzFiles.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::tools::model {

// Prepares a flat grid of one by one meters whose quads each hold four vertices of their own, so welding joins them and simplification takes most of its triangles.
class ModelPreparerTest : public ::testing::Test {
  protected:
    ModelPreparerTest() {
        app.write("haylen.json", R"({"name": "Prepare Test", "identifier": "com.haylen.app.prepare"})");
        save(makeGrid(1.0F));
    }

    // The grid with a side of a length in meters, whose mesh of lines draws its edges.
    [[nodiscard]] static test::GltfFiles::File makeGrid(float side) {
        std::vector<float> positions;
        std::vector<float> normals;
        std::vector<float> uvs;
        std::vector<std::uint16_t> indices;
        for (int row = 0; row < kCells; ++row) {
            for (int column = 0; column < kCells; ++column) {
                const auto first = static_cast<std::uint16_t>(positions.size() / 3);
                for (const auto [x, z] : {std::pair{column, row}, std::pair{column + 1, row}, std::pair{column, row + 1}, std::pair{column + 1, row + 1}}) {
                    const float u = static_cast<float>(x) / kCells;
                    const float v = static_cast<float>(z) / kCells;
                    positions.insert(positions.end(), {u * side, 0.0F, v * side});
                    normals.insert(normals.end(), {0.0F, 1.0F, 0.0F});
                    uvs.insert(uvs.end(), {u, v});
                }
                indices.insert(indices.end(), {first, static_cast<std::uint16_t>(first + 2), static_cast<std::uint16_t>(first + 1), static_cast<std::uint16_t>(first + 1), static_cast<std::uint16_t>(first + 2), static_cast<std::uint16_t>(first + 3)});
            }
        }

        test::GltfFiles::File file;
        const std::uint32_t positionsAt = test::GltfFiles::append(file.binary, positions);
        const std::uint32_t normalsAt = test::GltfFiles::append(file.binary, normals);
        const std::uint32_t uvsAt = test::GltfFiles::append(file.binary, uvs);
        const std::uint32_t indicesAt = test::GltfFiles::append(file.binary, indices);
        const std::size_t vertices = positions.size() / 3;
        file.document = {
            {"asset", {{"version", "2.0"}}}, {"buffers", {{{"byteLength", file.binary.size()}}}}, {"bufferViews", {{{"buffer", 0}, {"byteOffset", positionsAt}, {"byteLength", positions.size() * 4}}, {{"buffer", 0}, {"byteOffset", normalsAt}, {"byteLength", normals.size() * 4}}, {{"buffer", 0}, {"byteOffset", uvsAt}, {"byteLength", uvs.size() * 4}}, {{"buffer", 0}, {"byteOffset", indicesAt}, {"byteLength", indices.size() * 2}}}}, {"accessors", {{{"bufferView", 0}, {"componentType", 5126}, {"count", vertices}, {"type", "VEC3"}, {"min", {0.0, 0.0, 0.0}}, {"max", {side, 0.0F, side}}}, {{"bufferView", 1}, {"componentType", 5126}, {"count", vertices}, {"type", "VEC3"}}, {{"bufferView", 2}, {"componentType", 5126}, {"count", vertices}, {"type", "VEC2"}}, {{"bufferView", 3}, {"componentType", 5123}, {"count", indices.size()}, {"type", "SCALAR"}}}}, {"materials", {{{"name", "Grass"}}}}, {"meshes", {{{"name", "Grid"}, {"primitives", {{{"attributes", {{"POSITION", 0}, {"NORMAL", 1}, {"TEXCOORD_0", 2}}}, {"indices", 3}, {"material", 0}}}}}, {{"name", "Edges"}, {"primitives", {{{"attributes", {{"POSITION", 0}}}, {"mode", 1}}}}}}}, {"nodes", {{{"name", "Grid"}, {"mesh", 0}}, {{"name", "Edges"}, {"mesh", 1}}}}, {"scenes", {{{"nodes", {0, 1}}}}}, {"scene", 0},
        };
        return file;
    }

    void save(const test::GltfFiles::File& file) const {
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
        app.write("content/models/grid.glb", std::string(glb.begin(), glb.end()));
    }

    int run(std::vector<std::string> arguments, const std::string& model = "models/grid.glb") {
        output.str("");
        errors.str("");
        arguments.insert(arguments.begin(), {"prepare", "--app", app.getPath().generic_string(), "--model", model});
        return ModelTool(output, errors).run(arguments);
    }

    [[nodiscard]] gltf::GltfDocument3D read(std::string_view model = "models/grid.glb") const {
        const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
        return gltf::GltfReader3D::read(*package, model);
    }

    [[nodiscard]] std::string getPath(const std::string& asset) const {
        return (app.getPath() / "content" / asset).generic_string();
    }

    // Puts one of the test files of the engine into the content of the app.
    void take(const std::string& file, const std::string& asset) const {
        app.write("content/" + asset, test::TestFiles::readText(test::GltfFiles::getFolder() / "content" / file));
    }

    static constexpr int kCells = 8;
    static constexpr std::size_t kVertices = kCells * kCells * 4;
    static constexpr std::size_t kWelded = (kCells + 1) * (kCells + 1);

    test::TemporaryDirectory app;
    std::ostringstream output;
    std::ostringstream errors;
};

TEST_F(ModelPreparerTest, WeldsAndQuantizesTheMeshesAndKeepsAMeshOfLinesWithTheReason) {
    ASSERT_EQ(run({"--weld", "--optimize", "--quantize"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    const gltf::GltfMesh3D::Primitive& primitive = document.meshes[0].primitives.front();
    const gltf::GltfAccessor3D& normals = document.accessors[*primitive.findAttribute("NORMAL")];
    const gltf::GltfAccessor3D& uvs = document.accessors[*primitive.findAttribute("TEXCOORD_0")];
    EXPECT_EQ(document.accessors[*primitive.findAttribute("POSITION")].count, kWelded);
    EXPECT_EQ((std::pair{normals.componentType, normals.normalized}), (std::pair{gltf::GltfAccessor3D::ComponentType::Byte, true}));
    EXPECT_EQ(uvs.componentType, gltf::GltfAccessor3D::ComponentType::UnsignedShort);
    EXPECT_NE(std::ranges::find(document.extensionsRequired, "KHR_mesh_quantization"), document.extensionsRequired.end());
    EXPECT_EQ(primitive.material, 0U);
    EXPECT_EQ(document.meshes[1].primitives.front().mode, gltf::GltfMesh3D::Primitive::Mode::Lines);

    const std::vector<float> normal = gltf::AccessorReader3D::readFloats(document, *primitive.findAttribute("NORMAL"));
    EXPECT_FLOAT_EQ(normal[1], 1.0F);
    EXPECT_NE(output.str().find("Prepared the mesh 0 from " + std::to_string(kVertices) + " to " + std::to_string(kWelded) + " vertices and from 128 to 128 triangles.\n"), std::string::npos) << output.str();
    EXPECT_NE(output.str().find("Kept the mesh 1 as it is, since it draws points or lines.\n"), std::string::npos) << output.str();
}

// Many programs write a mesh in a tiny unit and scale it up in its node, so a weld of a fixed length would join whole letters of a label into one point.
TEST_F(ModelPreparerTest, WeldsAMeshSmallerThanAMillimeterWithoutLosingItsTriangles) {
    save(makeGrid(0.0004F));
    ASSERT_EQ(run({"--weld"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    const gltf::GltfMesh3D::Primitive& primitive = document.meshes[0].primitives.front();
    EXPECT_EQ(document.accessors[*primitive.findAttribute("POSITION")].count, kWelded);
    EXPECT_EQ(document.accessors[*primitive.indices].count, kCells * kCells * 6U);
}

// An accessor without a buffer view holds zeros, so the second primitive draws one triangle whose corners are one vertex, and the format takes no accessor of no elements in its place.
TEST_F(ModelPreparerTest, LeavesOutAPrimitiveWhoseTrianglesHaveNoArea) {
    test::GltfFiles::File file = makeGrid(1.0F);
    file.document["accessors"].push_back({{"componentType", 5123}, {"count", 3}, {"type", "SCALAR"}});
    core::Json& primitives = file.document["meshes"][0]["primitives"];
    core::Json flat = primitives[0];
    flat["indices"] = 4;
    primitives.insert(primitives.begin(), flat);
    save(file);
    ASSERT_EQ(run({"--weld"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    ASSERT_EQ(document.meshes[0].primitives.size(), 1U);
    EXPECT_EQ(document.accessors[*document.meshes[0].primitives.front().indices].count, kCells * kCells * 6U);
}

// The sets of texture coordinates of a primitive skip no number, so another reader refuses a file whose mesh brings only the second one.
TEST_F(ModelPreparerTest, GivesAMeshWithoutTextureCoordinatesTheFirstSetBesideThatOfItsLightmap) {
    take("icosphere.glb", "models/ball.glb");
    ASSERT_EQ(run({"--weld", "--lightmap-uvs"}, "models/ball.glb"), 0) << errors.str();

    const gltf::GltfDocument3D document = read("models/ball.glb");
    const gltf::GltfMesh3D::Primitive& primitive = document.meshes.at(0).primitives.front();
    ASSERT_TRUE(primitive.findAttribute("TEXCOORD_0"));
    ASSERT_TRUE(primitive.findAttribute("TEXCOORD_1"));
    const std::size_t vertices = document.accessors[*primitive.findAttribute("POSITION")].count;
    EXPECT_EQ(document.accessors[*primitive.findAttribute("TEXCOORD_0")].count, vertices);
    EXPECT_EQ(document.accessors[*primitive.findAttribute("TEXCOORD_1")].count, vertices);
}

TEST_F(ModelPreparerTest, AddsLevelsOfDetailThatTheReaderReadsAsTheLevelsOfTheNode) {
    ASSERT_EQ(run({"--weld", "--levels", "0.5,0.25"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    const gltf::GltfNode3D& node = document.nodes[0];
    ASSERT_EQ(node.lods.size(), 2U);
    EXPECT_EQ(node.lodCoverages, (std::vector<float>{0.25F, 0.0625F}));
    const std::size_t base = document.accessors[*document.meshes[0].primitives.front().indices].count;
    const std::size_t level = document.accessors[*document.meshes[*document.nodes[node.lods[0]].mesh].primitives.front().indices].count;
    EXPECT_LT(level, base);
    EXPECT_EQ(document.meshes[*document.nodes[node.lods[0]].mesh].primitives.front().material, 0U);
}

// A streamed model reads its coarse level alone, so that level names no vertex of the finer ones.
TEST_F(ModelPreparerTest, GivesTheLevelsOfAModelThatStreamsVerticesOfTheirOwn) {
    ASSERT_EQ(run({"--weld", "--levels", "0.5", "--stream"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    const gltf::GltfMesh3D::Primitive& fine = document.meshes[0].primitives.front();
    const gltf::GltfMesh3D::Primitive& coarse = document.meshes[*document.nodes[document.nodes[0].lods.at(0)].mesh].primitives.front();
    EXPECT_EQ(document.accessors[*fine.findAttribute("POSITION")].count, kWelded);
    EXPECT_LT(document.accessors[*coarse.findAttribute("POSITION")].count, kWelded);
    EXPECT_GT(document.accessors[*coarse.indices].count, 0U);
}

TEST_F(ModelPreparerTest, CompressesTheBuffersIntoAFileThatReadsTheSamePositions) {
    ASSERT_EQ(run({"--weld", "--output", getPath("models/plain.glb")}), 0) << errors.str();
    ASSERT_EQ(run({"--weld", "--compress", "meshopt"}), 0) << errors.str();

    const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
    const gltf::GltfDocument3D plain = gltf::GltfReader3D::read(*package, "models/plain.glb");
    const gltf::GltfDocument3D compressed = read();
    EXPECT_NE(std::ranges::find(compressed.extensionsRequired, "KHR_meshopt_compression"), compressed.extensionsRequired.end());
    const std::size_t plainPositions = *plain.meshes[0].primitives.front().findAttribute("POSITION");
    const std::size_t compressedPositions = *compressed.meshes[0].primitives.front().findAttribute("POSITION");
    EXPECT_EQ(gltf::AccessorReader3D::readFloats(compressed, compressedPositions), gltf::AccessorReader3D::readFloats(plain, plainPositions));
    EXPECT_LT(std::filesystem::file_size(app.getPath() / "content/models/grid.glb"), std::filesystem::file_size(app.getPath() / "content/models/plain.glb"));
}

// The cube of `EXT_mesh_manifold` holds its faces in two primitives over 24 vertices, which the preparation welds, orders, quantizes and compresses, and the reader, which checks that every edge of the manifold meets one edge that runs the other way, reads a solid of eight corners again.
TEST_F(ModelPreparerTest, KeepsTheManifoldOfAMeshClosedThroughThePreparation) {
    take("manifold.glb", "models/block.glb");
    ASSERT_EQ(run({"--weld", "--optimize", "--quantize", "--compress", "meshopt", "--levels", "0.5"}, "models/block.glb"), 0) << errors.str();

    const gltf::GltfDocument3D document = read("models/block.glb");
    const gltf::GltfMesh3D& block = document.meshes.at(0);
    ASSERT_TRUE(block.manifold);
    ASSERT_EQ(block.primitives.size(), 2U);
    EXPECT_EQ(document.accessors[*block.primitives[0].indices].bufferView, document.accessors[*block.primitives[1].indices].bufferView);
    EXPECT_EQ(block.manifold->primitive.findAttribute("POSITION"), block.primitives[0].findAttribute("POSITION"));
    const std::vector<std::uint32_t> corners = gltf::AccessorReader3D::readUnsigned(document, *block.manifold->primitive.indices);
    EXPECT_EQ(corners.size(), 36U);
    EXPECT_EQ(std::set<std::uint32_t>(corners.begin(), corners.end()).size(), 8U);
    for (const gltf::GltfMesh3D& mesh : document.meshes) {
        EXPECT_EQ(mesh.manifold.has_value(), &mesh == &block);
    }
}

TEST_F(ModelPreparerTest, KeepsTheCompressedSplatsOfAScan) {
    const std::vector<std::uint8_t> spz = test::SpzFiles::write(test::SpzFiles::two(4));
    const std::vector<std::uint8_t> glb = test::GltfFiles::glb(test::GltfFiles::compressedSplats(spz, 2));
    app.write("content/models/scan.glb", std::string(glb.begin(), glb.end()));
    ASSERT_EQ(run({"--weld", "--compress", "meshopt"}, "models/scan.glb"), 0) << errors.str();

    const gltf::GltfDocument3D document = read("models/scan.glb");
    const auto& splatting = document.meshes.at(0).primitives.at(0).gaussianSplatting;
    ASSERT_TRUE(splatting && splatting->spzBufferView);
    EXPECT_TRUE(std::ranges::equal(document.getViewBytes(*splatting->spzBufferView), spz));
}

// A cloud gains an octree when it holds more points than the preparation names, each point in the cube of its node with the normal and the color it had, plain in the file under every compression, and a second preparation keeps the octree of the first one.
TEST_F(ModelPreparerTest, SplitsLargeCloudsOfPointsIntoOctrees) {
    constexpr std::size_t kLarge = 40'000;
    constexpr std::size_t kSmall = 500;
    math::Random random(204);
    std::vector<float> positions;
    std::vector<float> colors;
    std::vector<float> normals;
    for (std::size_t value = 0; value < kLarge * 3; ++value) {
        const float axis = static_cast<float>(random.range(0, 255)) / 255.0F;
        positions.push_back(axis * 4.0F - 2.0F);
        colors.push_back(axis);
        normals.push_back(value % 3 == 1 ? 1.0F : 0.0F);
    }

    test::GltfFiles::File file;
    file.document = {{"asset", {{"version", "2.0"}}}, {"buffers", {{{"byteLength", 0}}}}, {"bufferViews", core::Json::array()}, {"accessors", core::Json::array()}};
    for (const std::size_t count : {kLarge, kSmall}) {
        const core::Json attributes = {{"POSITION", test::GltfFiles::addAccessor(file, std::span(positions).first(count * 3), "VEC3", count)}, {"NORMAL", test::GltfFiles::addAccessor(file, std::span(normals).first(count * 3), "VEC3", count)}, {"COLOR_0", test::GltfFiles::addAccessor(file, std::span(colors).first(count * 3), "VEC3", count)}};
        file.document["accessors"][attributes["POSITION"].get<std::size_t>()].update({{"min", {-2, -2, -2}}, {"max", {2, 2, 2}}});
        file.document["meshes"].push_back({{"primitives", {{{"attributes", attributes}, {"mode", 0}}}}});
    }

    // Triangles beside a cloud stay as they are, and the tool says so.
    core::Json& beside = file.document["meshes"][1]["primitives"];
    beside.push_back({{"attributes", beside[0]["attributes"]}, {"mode", 5}});

    const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
    app.write("content/models/scan.glb", std::string(glb.begin(), glb.end()));
    ASSERT_EQ(run({"--compress", "meshopt", "--octree-above", "500"}, "models/scan.glb"), 0) << errors.str();
    EXPECT_FALSE(read("models/scan.glb").meshes.at(1).primitives.front().octree);
    ASSERT_EQ(run({"--weld", "--compress", "meshopt", "--octree-above", "0"}, "models/scan.glb"), 0) << errors.str();
    EXPECT_EQ(output.str().find("Kept the mesh 0"), std::string::npos) << output.str();
    EXPECT_NE(output.str().find("Kept the mesh 1"), std::string::npos) << output.str();

    const gltf::GltfDocument3D document = read("models/scan.glb");
    for (const gltf::GltfMesh3D& mesh : document.meshes) {
        const gltf::GltfMesh3D::Primitive& cloud = mesh.primitives.front();
        ASSERT_TRUE(cloud.octree);
        const std::size_t count = document.accessors[*cloud.findAttribute("POSITION")].count;

        // The reader refuses a node with more points than a node may hold and a table that leaves a point of the file out or names it twice.
        const graphics3d::PointOctree3D octree = graphics3d::PointOctree3D::read(document.getViewBytes(cloud.octree->bufferView), count, cloud.octree->corner, cloud.octree->size, document.file);
        for (const gltf::GltfMesh3D::Attribute& attribute : cloud.attributes) {
            EXPECT_FALSE(document.bufferViews[*document.accessors[attribute.accessor].bufferView].compression) << attribute.name;
        }

        const std::vector<float> places = gltf::AccessorReader3D::readFloats(document, *cloud.findAttribute("POSITION"));
        const std::vector<float> tints = gltf::AccessorReader3D::readFloats(document, *cloud.findAttribute("COLOR_0"));
        const std::vector<float> facings = gltf::AccessorReader3D::readFloats(document, *cloud.findAttribute("NORMAL"));
        ASSERT_EQ(tints.size(), places.size());

        // Every place that a point of the scan had is there once.
        std::set<std::array<float, 3>> scanned;
        std::set<std::array<float, 3>> kept;
        const std::size_t before = mesh.primitives.size() == 1 ? kLarge : kSmall;
        for (std::size_t value = 0; value < before * 3; value += 3) {
            scanned.insert({positions[value], positions[value + 1], positions[value + 2]});
        }
        for (std::size_t value = 0; value < places.size(); value += 3) {
            kept.insert({places[value], places[value + 1], places[value + 2]});
        }

        EXPECT_EQ(kept.size(), count);
        EXPECT_EQ(kept, scanned);
        std::size_t mistakes = 0;
        for (const graphics3d::PointOctree3D::Node& node : octree.getNodes()) {
            const math::Box3D cube = math::Box3D{node.corner, node.corner + math::Vec3{node.size, node.size, node.size}}.expanded(1e-5F);
            for (std::size_t point = node.firstPoint; point < std::size_t{node.firstPoint} + node.count; ++point) {
                mistakes += cube.contains(math::Vec3{places[point * 3], places[point * 3 + 1], places[point * 3 + 2]}) ? 0U : 1U;
            }
        }

        for (std::size_t value = 0; value < places.size(); ++value) {
            mistakes += std::abs(places[value] - (tints[value] * 4.0F - 2.0F)) < 1e-3F && facings[value] == (value % 3 == 1 ? 1.0F : 0.0F) ? 0U : 1U;
        }

        EXPECT_EQ(mistakes, 0U);
    }
}

TEST_F(ModelPreparerTest, WritesAGltfFileWithItsOneBufferBesideItAndKeepsTheImageOfTheApp) {
    take("cube/cube.gltf", "models/red cube/cube 1.gltf");
    take("cube/cube.bin", "models/red cube/cube.bin");
    take("textures/checker-board.png", "models/textures/checker-board.png");
    ASSERT_EQ(run({"--weld", "--texture-formats", "none"}, "models/red cube/cube 1.gltf"), 0) << errors.str();

    const core::Json json = core::Json::parse(test::TestFiles::readText(getPath("models/red cube/cube 1.gltf")));
    EXPECT_EQ(json["buffers"].size(), 1U);
    EXPECT_EQ(json["buffers"][0]["uri"], "cube%201.gltf.bin");
    EXPECT_EQ(std::filesystem::file_size(getPath("models/red cube/cube 1.gltf.bin")), json["buffers"][0]["byteLength"].get<std::size_t>());

    std::filesystem::remove(getPath("models/red cube/cube.bin"));
    const gltf::GltfDocument3D document = read("models/red cube/cube 1.gltf");
    EXPECT_EQ(document.images.at(0).path, "models/textures/checker-board.png");
    EXPECT_EQ(document.images.at(0).mimeType, "image/png");
    EXPECT_EQ(output.str().find("image"), std::string::npos) << output.str();
}

TEST_F(ModelPreparerTest, EncodesTheImagesInsideAFileByWhatItsMaterialsRead) {
    take("textured-materials.glb", "models/crate.glb");
    ASSERT_EQ(run({"--texture-formats", "none"}, "models/crate.glb"), 0) << errors.str();

    const gltf::GltfDocument3D document = read("models/crate.glb");
    EXPECT_EQ(document.extensionsRequired, (std::vector<std::string>{"KHR_texture_basisu"}));
    ASSERT_EQ(document.images.size(), 3U);
    const std::vector<graphics::Texture::ColorSpace> spaces{graphics::Texture::ColorSpace::Srgb, graphics::Texture::ColorSpace::Linear, graphics::Texture::ColorSpace::Linear};
    for (std::size_t image = 0; image < document.images.size(); ++image) {
        EXPECT_FALSE(document.textures[image].source);
        EXPECT_EQ(document.textures[image].extensions.at("KHR_texture_basisu").at("source"), image);
        EXPECT_EQ(document.images[image].mimeType, "image/ktx2");
        const graphics::KtxTexture texture = graphics::KtxTexture::read(document.getImageBytes(image), graphics::Image::kMaxSide, {});
        EXPECT_EQ(texture.colorSpace, spaces[image]) << image;
        EXPECT_GT(texture.levels.size(), 1U);
    }
    EXPECT_NE(output.str().find("Encoded the image 2 of "), std::string::npos) << output.str();
}

TEST_F(ModelPreparerTest, LeavesOutTheFallbackOfAnImageThatItEncoded) {
    take("texture-webp.glb", "models/sign.glb");
    ASSERT_EQ(run({"--texture-formats", "none"}, "models/sign.glb"), 0) << errors.str();

    const gltf::GltfDocument3D document = read("models/sign.glb");
    EXPECT_EQ(document.images.size(), 1U);
    EXPECT_FALSE(document.textures.at(0).source);
    EXPECT_FALSE(document.textures.at(0).extensions.contains("EXT_texture_webp"));
    EXPECT_EQ(document.textures.at(0).extensions.at("KHR_texture_basisu").at("source"), 0);
    EXPECT_EQ(document.extensionsUsed, (std::vector<std::string>{"KHR_texture_basisu", "KHR_xmp_json_ld"}));
}

TEST_F(ModelPreparerTest, KeepsTheImagesAndTheProfilesOfLights) {
    take("image-light.glb", "models/studio.glb");
    take("light-profile.glb", "models/lamps.glb");
    const gltf::GltfDocument3D studio = read("models/studio.glb");
    const gltf::GltfDocument3D lamps = read("models/lamps.glb");
    ASSERT_EQ(run({"--weld", "--texture-formats", "none"}, "models/studio.glb"), 0) << errors.str();
    EXPECT_NE(output.str().find("Kept the image 0 as it is, since the engine reads its pixels for a layer of a material, a light, a procedural graph or the start of a video.\n"), std::string::npos) << output.str();
    ASSERT_EQ(run({"--compress", "meshopt"}, "models/lamps.glb"), 0) << errors.str();

    const gltf::GltfDocument3D preparedStudio = read("models/studio.glb");
    const gltf::GltfDocument3D preparedLamps = read("models/lamps.glb");
    EXPECT_EQ(preparedStudio.imageLights.at(0).specularImages, studio.imageLights.at(0).specularImages);
    for (std::size_t image = 0; image < studio.images.size(); ++image) {
        EXPECT_TRUE(std::ranges::equal(preparedStudio.getImageBytes(image), studio.getImageBytes(image))) << image;
    }
    for (std::size_t profile = 0; profile < lamps.lightProfiles.size(); ++profile) {
        EXPECT_TRUE(std::ranges::equal(preparedLamps.getLightProfileBytes(profile), lamps.getLightProfileBytes(profile))) << profile;
    }
}

TEST_F(ModelPreparerTest, KeepsTheVideosOfTexturesAndTheImageThatEachOneStartsFrom) {
    take("texture-video.glb", "models/screen.glb");
    const gltf::GltfDocument3D screen = read("models/screen.glb");
    ASSERT_EQ(run({"--weld", "--texture-formats", "none"}, "models/screen.glb"), 0) << errors.str();
    EXPECT_NE(output.str().find("Kept the image 0 as it is, "), std::string::npos) << output.str();

    const gltf::GltfDocument3D prepared = read("models/screen.glb");
    ASSERT_EQ(prepared.videos.size(), screen.videos.size());
    for (std::size_t video = 0; video < screen.videos.size(); ++video) {
        EXPECT_TRUE(std::ranges::equal(prepared.getVideoBytes(video), screen.getVideoBytes(video))) << video;
    }
}

// The graph of the wall is the one that the GPU tests compile and compare with its painted texture, and the file reads its package by a relative path beside the slot that still holds the graph.
TEST_F(ModelPreparerTest, TurnsTheProceduralGraphsOfAMaterialIntoAMaterialGraph) {
    take("texture-procedural-wall.gltf", "models/wall.gltf");
    ASSERT_EQ(run({"--output", getPath("models/out.gltf"), "--procedural-shaders"}, "models/wall.gltf"), 0) << errors.str();
    const auto written = core::Json::parse(test::TestFiles::readText(getPath("models/out.gltf.material-0.materialgraph")));
    EXPECT_EQ(written, core::Json::parse(test::TestFiles::readText(test::TestPaths::getData() / "shaders" / "texture-procedural-wall.materialgraph"))) << written.dump(2);

    app.write("content/models/out.gltf.material-0.shader", "package");
    const gltf::GltfDocument3D document = read("models/out.gltf");
    const gltf::GltfMaterial3D& tiles = document.materials.at(0);
    ASSERT_TRUE(tiles.shader.has_value());
    EXPECT_EQ(tiles.shader->path, "models/out.gltf.material-0.shader");
    EXPECT_EQ(tiles.shader->data.size(), 7U);
    ASSERT_EQ(tiles.shader->textures.size(), 1U);
    EXPECT_TRUE(tiles.shader->textures[0].isColor);
    EXPECT_TRUE(tiles.baseColorTexture.has_value());
}

// A material with a layer that no material graph draws, and a graph that reads the position of the surface, stay with the textures that the engine paints, each with its reason.
TEST_F(ModelPreparerTest, KeepsTheProceduralTexturesThatNoShaderDraws) {
    take("texture-procedural.glb", "models/cubes.glb");
    ASSERT_EQ(run({"--output", getPath("models/out.glb"), "--procedural-shaders"}, "models/cubes.glb"), 0) << errors.str();
    EXPECT_NE(output.str().find("Turned the material 0 into a material graph."), std::string::npos) << output.str();
    EXPECT_NE(output.str().find("Kept the procedural textures of the material 1 as they are, since "), std::string::npos) << output.str();
    EXPECT_NE(output.str().find("Kept the base color texture of the material 2 as it is, since "), std::string::npos) << output.str();
    EXPECT_FALSE(std::filesystem::exists(getPath("models/out.glb.material-1.materialgraph")));
}

TEST_F(ModelPreparerTest, KeepsTheOriginAndTheLicenseOfTheFileInItsMetadata) {
    take("cube.glb", "models/cube.glb");
    ASSERT_EQ(run({"--source", "models/cube.fbx"}, "models/cube.glb"), 0) << errors.str();
    const std::string first = test::TestFiles::readText(getPath("models/cube.glb"));
    ASSERT_EQ(run({}, "models/cube.glb"), 0) << errors.str();

    const gltf::GltfDocument3D document = read("models/cube.glb");
    const core::Json* packet = document.findXmpPacket(document.asset.extensions);
    ASSERT_NE(packet, nullptr);
    EXPECT_EQ(packet->at("dc:source"), "models/cube.fbx");
    EXPECT_EQ(packet->at("dc:rights").at("rdf:_1").at("@value"), "Made for the tests of Haylen.");
    EXPECT_FALSE(packet->contains("dc:creator"));
    EXPECT_EQ(test::TestFiles::readText(getPath("models/cube.glb")), first);
}

// A file only uses an extension that the engine does not know, so it never stops a preparation. The first one holds no number that could name data, and the packet of the second one is such a number for all that the tool knows.
TEST_F(ModelPreparerTest, KeepsAnUnknownExtensionWithoutNumbersAndLeavesOutAnotherOneByName) {
    test::GltfFiles::File file = makeGrid(1.0F);
    file.document["extensionsUsed"] = {"VENDOR_label", "KHR_xmp"};
    file.document["extensions"] = {{"KHR_xmp", {{"packets", {{{"dc:title", "Grid"}}}}}}};
    file.document["asset"]["extensions"] = {{"KHR_xmp", {{"packet", 0}}}};
    file.document["nodes"][0]["extensions"] = {{"VENDOR_label", {{"text", "Field"}}}};
    save(file);
    ASSERT_EQ(run({"--weld"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    EXPECT_NE(std::ranges::find(document.extensionsUsed, "VENDOR_label"), document.extensionsUsed.end());
    EXPECT_EQ(std::ranges::find(document.extensionsUsed, "KHR_xmp"), document.extensionsUsed.end());
    EXPECT_NE(output.str().find("Left out the extension \"KHR_xmp\", which Haylen does not read, since its data may name parts of the file that moved.\n"), std::string::npos) << output.str();
}

TEST_F(ModelPreparerTest, RefusesAnOutputThatIsNoGltfFileAndLevelsThatDoNotShrink) {
    EXPECT_EQ(run({"--output", "models/grid.obj"}), 1);
    EXPECT_EQ(errors.str(), "Error: The output \"models/grid.obj\" is no glTF file. A preparation writes \".glb\" and \".gltf\" files, such as \"models/ship.glb\".\n");
    EXPECT_EQ(run({"--levels", "0.5,0.75"}), 1);
    EXPECT_EQ(errors.str(), "Error: The share 0.75 of a level of detail must lie above 0 and below the share of the level before it, which is 0.5.\n");
}

} // namespace haylen::tools::model
