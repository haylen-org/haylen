#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/PointOctree3D.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/spatial/MeshBvh3D.hpp"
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

    // A ball of `rings` times twice as many quads, whose top quarter takes a second material.
    [[nodiscard]] static test::GltfFiles::File makeBall(int rings) {
        std::vector<float> positions;
        std::vector<float> normals;
        std::array<std::vector<std::uint16_t>, 2> parts;
        // clang-format off
        const auto addShell = [&positions, &normals, &parts, rings](float radius, int from, int to) {
            const auto first = static_cast<int>(positions.size() / 3);
            const int across = rings * 2;
            for (int ring = from; ring <= to; ++ring) {
                for (int column = 0; column <= across; ++column) {
                    const float down = std::numbers::pi_v<float> * static_cast<float>(ring) / static_cast<float>(rings);
                    const float around = 2.0F * std::numbers::pi_v<float> * static_cast<float>(column % across) / static_cast<float>(across);
                    const math::Vec3 normal{std::sin(down) * std::cos(around), std::cos(down), std::sin(down) * std::sin(around)};
                    normals.insert(normals.end(), {normal.x, normal.y, normal.z});
                    positions.insert(positions.end(), {normal.x * radius, normal.y * radius, normal.z * radius});
                }
            }
            for (int ring = 0; ring < to - from; ++ring) {
                for (int column = 0; column < across; ++column) {
                    const int corner = first + ring * (across + 1) + column;
                    std::vector<std::uint16_t>& part = parts.at(from + ring < rings / 4 ? 1 : 0);
                    for (const int vertex : {corner, corner + 1, corner + across + 1, corner + 1, corner + across + 2, corner + across + 1}) {
                        part.push_back(static_cast<std::uint16_t>(vertex));
                    }
                }
            }
        };
        // clang-format on
        addShell(1.0F, 0, rings);

        test::GltfFiles::File file{.document = {{"asset", {{"version", "2.0"}}}, {"buffers", core::Json::array({core::Json::object()})}}, .binary = {}};
        const std::size_t vertices = positions.size() / 3;
        addPositions(file, positions);
        test::GltfFiles::addAccessor(file, normals, "VEC3", vertices);
        core::Json primitives = core::Json::array();
        for (const std::vector<std::uint16_t>& part : parts) {
            const std::uint32_t offset = test::GltfFiles::append(file.binary, part);
            file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", part.size() * 2}});
            file.document["accessors"].push_back({{"bufferView", file.document["bufferViews"].size() - 1}, {"componentType", 5123}, {"count", part.size()}, {"type", "SCALAR"}});
            primitives.push_back({{"attributes", {{"POSITION", 0}, {"NORMAL", 1}}}, {"indices", file.document["accessors"].size() - 1}, {"material", primitives.size()}});
        }
        file.document["buffers"][0]["byteLength"] = file.binary.size();
        file.document["materials"] = {{{"name", "Skin"}}, {{"name", "Cap"}}};
        file.document["meshes"] = {{{"name", "Ball"}, {"primitives", primitives}}};
        file.document["nodes"] = {{{"name", "Ball"}, {"mesh", 0}}, {{"name", "Other"}, {"mesh", 0}}};
        file.document["scenes"] = {{{"nodes", {0, 1}}}};
        file.document["scene"] = 0;
        return file;
    }

    // A straight arm of two bones along the x axis, whose skin turns its half past the middle and whose rings share the turn close to it.
    [[nodiscard]] static test::GltfFiles::File makeArm() {
        std::vector<float> positions;
        std::vector<float> normals;
        std::vector<std::uint16_t> joints;
        std::vector<float> weights;
        std::vector<std::uint16_t> indices;
        for (int ring = 0; ring <= kArmRings; ++ring) {
            const float along = static_cast<float>(ring) / kArmRings * 2.0F - 1.0F;
            const float share = std::clamp(along * 4.0F + 0.5F, 0.0F, 1.0F);
            for (int column = 0; column < kArmColumns; ++column) {
                const float around = 2.0F * std::numbers::pi_v<float> * static_cast<float>(column) / kArmColumns;
                normals.insert(normals.end(), {0.0F, std::cos(around), std::sin(around)});
                positions.insert(positions.end(), {along, std::cos(around) * 0.15F, std::sin(around) * 0.15F});
                joints.insert(joints.end(), {0, 1, 0, 0});
                weights.insert(weights.end(), {1.0F - share, share, 0.0F, 0.0F});
                if (ring < kArmRings) {
                    const int corner = ring * kArmColumns + column;
                    const int next = ring * kArmColumns + (column + 1) % kArmColumns;
                    for (const int vertex : {corner, next, corner + kArmColumns, next, next + kArmColumns, corner + kArmColumns}) {
                        indices.push_back(static_cast<std::uint16_t>(vertex));
                    }
                }
            }
        }

        test::GltfFiles::File file{.document = {{"asset", {{"version", "2.0"}}}, {"buffers", core::Json::array({core::Json::object()})}}, .binary = {}};
        const std::size_t vertices = positions.size() / 3;
        addPositions(file, positions);
        test::GltfFiles::addAccessor(file, normals, "VEC3", vertices);
        test::GltfFiles::addAccessor(file, weights, "VEC4", vertices);
        std::uint32_t offset = test::GltfFiles::append(file.binary, joints);
        file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", joints.size() * 2}});
        file.document["accessors"].push_back({{"bufferView", 3}, {"componentType", 5123}, {"count", vertices}, {"type", "VEC4"}});
        offset = test::GltfFiles::append(file.binary, indices);
        file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", indices.size() * 2}});
        file.document["accessors"].push_back({{"bufferView", 4}, {"componentType", 5123}, {"count", indices.size()}, {"type", "SCALAR"}});
        file.document["buffers"][0]["byteLength"] = file.binary.size();
        // clang-format off
        file.document["meshes"] = core::Json::parse(R"([{"name": "Arm", "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "WEIGHTS_0": 2, "JOINTS_0": 3}, "indices": 4}]}])");
        file.document["skins"] = core::Json::parse(R"([{"joints": [1, 2]}])");
        file.document["nodes"] = core::Json::parse(R"([{"name": "Arm", "mesh": 0, "skin": 0}, {"name": "Shoulder", "children": [2]}, {"name": "Elbow"}])");
        file.document["scenes"] = core::Json::parse(R"([{"nodes": [0, 1]}])");
        // clang-format on
        file.document["scene"] = 0;
        return file;
    }

    // The places of the vertices of the arm once its elbow bends by an angle in radians.
    [[nodiscard]] static std::vector<float> bendArm(std::span<const float> positions, std::span<const float> weights, float angle) {
        std::vector<float> bent;
        for (std::size_t vertex = 0; vertex < positions.size() / 3; ++vertex) {
            const float x = positions[vertex * 3];
            const float y = positions[vertex * 3 + 1];
            const float share = weights[vertex * 4 + 1];
            bent.insert(bent.end(), {x * (1.0F - share) + (x * std::cos(angle) - y * std::sin(angle)) * share, y * (1.0F - share) + (x * std::sin(angle) + y * std::cos(angle)) * share, positions[vertex * 3 + 2]});
        }
        return bent;
    }

    // Adds the accessor of the positions with the bounds that glTF asks of it.
    static void addPositions(test::GltfFiles::File& file, const std::vector<float>& positions) {
        std::array<float, 3> least{positions[0], positions[1], positions[2]};
        std::array<float, 3> most = least;
        for (std::size_t value = 0; value < positions.size(); ++value) {
            least.at(value % 3) = std::min(least.at(value % 3), positions[value]);
            most.at(value % 3) = std::max(most.at(value % 3), positions[value]);
        }

        core::Json& accessor = file.document["accessors"][test::GltfFiles::addAccessor(file, positions, "VEC3", positions.size() / 3)];
        accessor["min"] = least;
        accessor["max"] = most;
    }

    // Boards of a dense grid on each side, which stand beside each other before a light box, the last of them.
    [[nodiscard]] static test::GltfFiles::File makeCrate() {
        std::vector<float> positions;
        std::vector<float> normals;
        std::vector<float> colors;
        std::vector<std::uint16_t> indices;
        for (int board = 0; board < kBoards; ++board) {
            const bool box = board + 1 == kBoards;
            const math::Vec3 middle = box ? math::Vec3{} : math::Vec3{static_cast<float>(board) * 0.5F - 0.75F, 0.0F, 1.1F};
            const math::Vec3 half = box ? math::Vec3{1.0F, 1.0F, 1.0F} : math::Vec3{0.22F, 1.0F, 0.08F};
            for (int face = 0; face < 6; ++face) {
                const float side = face % 2 == 0 ? 1.0F : -1.0F;
                const std::array<math::Vec3, 3> axes{{{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}}};
                const math::Vec3 normal = axes.at(static_cast<std::size_t>(face / 2)) * side;
                const math::Vec3 along = axes.at(static_cast<std::size_t>((face / 2 + 1) % 3));
                const math::Vec3 up = math::Vec3::cross(normal, along);
                const auto first = static_cast<std::uint16_t>(positions.size() / 3);
                for (int row = 0; row <= kBoardCells; ++row) {
                    for (int column = 0; column <= kBoardCells; ++column) {
                        const math::Vec3 place = middle + (normal + along * (static_cast<float>(column) * 2.0F / kBoardCells - 1.0F) + up * (static_cast<float>(row) * 2.0F / kBoardCells - 1.0F)) * half;
                        const float color = box ? 1.0F : 0.1F;
                        positions.insert(positions.end(), {place.x, place.y, place.z});
                        normals.insert(normals.end(), {normal.x, normal.y, normal.z});
                        colors.insert(colors.end(), {color, color, color});
                    }
                }
                for (int cell = 0; cell < kBoardCells * kBoardCells; ++cell) {
                    const int corner = first + cell / kBoardCells * (kBoardCells + 1) + cell % kBoardCells;
                    for (const int vertex : {corner, corner + 1, corner + kBoardCells + 1, corner + 1, corner + kBoardCells + 2, corner + kBoardCells + 1}) {
                        indices.push_back(static_cast<std::uint16_t>(vertex));
                    }
                }
            }
        }

        test::GltfFiles::File file{.document = {{"asset", {{"version", "2.0"}}}, {"buffers", core::Json::array({core::Json::object()})}}, .binary = {}};
        const std::size_t vertices = positions.size() / 3;
        addPositions(file, positions);
        test::GltfFiles::addAccessor(file, normals, "VEC3", vertices);
        test::GltfFiles::addAccessor(file, colors, "VEC3", vertices);
        const std::uint32_t offset = test::GltfFiles::append(file.binary, indices);
        file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", indices.size() * 2}});
        file.document["accessors"].push_back({{"bufferView", file.document["bufferViews"].size() - 1}, {"componentType", 5123}, {"count", indices.size()}, {"type", "SCALAR"}});
        file.document["buffers"][0]["byteLength"] = file.binary.size();
        file.document["meshes"] = {{{"name", "Crate"}, {"primitives", {{{"attributes", {{"POSITION", 0}, {"NORMAL", 1}, {"COLOR_0", 2}}}, {"indices", 3}}}}}};
        file.document["nodes"] = {{{"name", "Crate"}, {"mesh", 0}}};
        file.document["scenes"] = {{{"nodes", {0}}}};
        file.document["scene"] = 0;
        return file;
    }

    // The triangles of each level of the first node, from the finest on.
    [[nodiscard]] static std::vector<std::size_t> countLevels(const gltf::GltfDocument3D& document) {
        std::vector<std::size_t> meshes{*document.nodes[0].mesh};
        std::ranges::transform(document.nodes[0].lods, std::back_inserter(meshes), [&document](std::size_t level) { return *document.nodes[level].mesh; });
        std::vector<std::size_t> triangles;
        for (const std::size_t mesh : meshes) {
            std::size_t corners = 0;
            for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes[mesh].primitives) {
                corners += document.accessors[*primitive.indices].count;
            }
            triangles.push_back(corners / 3);
        }
        return triangles;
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
        const std::unique_ptr<io::Package> package = io::Package::openFolder(app.getPath());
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
    static constexpr int kArmRings = 40;
    static constexpr int kArmColumns = 16;
    static constexpr int kBoards = 5;
    static constexpr int kBoardCells = 6;
    static constexpr std::uint32_t kBoardVertices = 6 * (kBoardCells + 1) * (kBoardCells + 1);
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

// A build gives every model levels, whose triangles about halve while their errors grow, and leaves the rest of the file as it is: the accessors, the vertices and an extension that names a part of the file by its place.
TEST_F(ModelPreparerTest, FindsTheLevelsOfAModelAndLeavesTheRestOfItsFileAsItIs) {
    test::GltfFiles::File file = makeBall(24);
    file.document["extensionsUsed"] = {"ACME_marks"};
    file.document["extensions"]["ACME_marks"] = {{"accessor", 3}, {"node", 1}};
    save(file);
    ASSERT_EQ(run({"--automatic-levels"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    const std::vector<std::size_t> levels = countLevels(document);
    const std::vector<float>& moved = document.nodes[0].lodErrors;
    ASSERT_GE(levels.size(), 3U);
    ASSERT_EQ(moved.size(), levels.size() - 1);
    EXPECT_TRUE(std::ranges::is_sorted(moved));
    for (std::size_t level = 1; level < levels.size(); ++level) {
        EXPECT_LE(levels[level] * 4, levels[level - 1] * 3) << level;
    }
    EXPECT_LT(moved.front(), 0.01F);
    EXPECT_EQ(document.nodes[1].lodErrors, moved);

    const std::vector<std::uint8_t> glb = test::TestFiles::read(getPath("models/grid.glb"));
    const test::GltfFiles::File written = test::GltfFiles::unpack(glb);
    EXPECT_TRUE(std::equal(file.binary.begin(), file.binary.end(), written.binary.begin()));
    EXPECT_EQ(written.document["extensions"], file.document["extensions"]);
    for (std::size_t accessor = 0; accessor < file.document["accessors"].size(); ++accessor) {
        EXPECT_EQ(written.document["accessors"][accessor], file.document["accessors"][accessor]);
    }
    for (const std::size_t level : document.nodes[0].lods) {
        EXPECT_EQ(document.meshes[*document.nodes[level].mesh].primitives.front().findAttribute("POSITION"), std::optional<std::size_t>(0));
    }
}

// The edge between two materials keeps every vertex, since each side simplifies alone and a moved vertex would open a crack.
TEST_F(ModelPreparerTest, KeepsTheEdgeBetweenTheMaterialsOfALevelClosed) {
    save(makeBall(16));
    ASSERT_EQ(run({"--automatic-levels"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    const std::vector<float> positions = gltf::AccessorReader3D::readFloats(document, 0);
    // clang-format off
    const auto findEdge = [&document, &positions](std::size_t mesh, std::size_t primitive) {
        const float height = std::cos(std::numbers::pi_v<float> * 0.25F);
        std::set<std::pair<float, float>> edge;
        for (const std::uint32_t corner : gltf::AccessorReader3D::readUnsigned(document, *document.meshes[mesh].primitives[primitive].indices)) {
            if (std::abs(positions[corner * 3 + 1] - height) < 1.0e-5F) {
                edge.emplace(positions[corner * 3], positions[corner * 3 + 2]);
            }
        }
        return edge;
    };
    // clang-format on
    ASSERT_FALSE(document.nodes[0].lods.empty());
    for (const std::size_t level : document.nodes[0].lods) {
        const std::size_t mesh = *document.nodes[level].mesh;
        EXPECT_EQ(findEdge(mesh, 0).size(), 32U);
        EXPECT_EQ(findEdge(mesh, 0), findEdge(mesh, 1));
    }
}

// An arm is straight at rest, where its middle needs no vertex, and each of its levels still bends at the elbow as the arm does, within two pixels of the size that the level starts to draw at.
TEST_F(ModelPreparerTest, BendsTheLevelsOfASkinnedModelAsItsFinestShape) {
    save(makeArm());
    ASSERT_EQ(run({"--automatic-levels"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    const std::vector<float> bent = bendArm(gltf::AccessorReader3D::readFloats(document, 0), gltf::AccessorReader3D::readFloats(document, 2), 1.2F);
    const gltf::GltfNode3D& arm = document.nodes[0];
    ASSERT_FALSE(arm.lods.empty());
    for (std::size_t level = 0; level < arm.lods.size(); ++level) {
        const gltf::GltfNode3D& node = document.nodes[arm.lods[level]];
        EXPECT_EQ(node.skin, arm.skin);
        const spatial3d::MeshBvh3D shape(bent, gltf::AccessorReader3D::readUnsigned(document, *document.meshes[*node.mesh].primitives[0].indices));
        float moved = 0.0F;
        for (std::size_t vertex = 0; vertex < bent.size(); vertex += 3) {
            const math::Vec3 place{bent[vertex], bent[vertex + 1], bent[vertex + 2]};
            moved = std::max(moved, math::Vec3::distance(shape.closestPoint(place).value().point, place));
        }
        const float pixel = arm.lodErrors[level] * 2.0F;
        EXPECT_LE(moved, pixel * 2.0F) << level;
    }
}

// A morph target may raise a shape out of vertices that the mesh at rest can spare, so every level keeps each vertex that a target moves, with the targets.
TEST_F(ModelPreparerTest, KeepsEveryVertexThatAMorphTargetMoves) {
    test::GltfFiles::File file = makeBall(24);
    const std::vector<float> positions = gltf::AccessorReader3D::readFloats(gltf::GltfReader3D::read(test::GltfFiles::glb(file), "ball.glb"), 0);
    std::vector<float> offsets(positions.size(), 0.0F);
    for (std::size_t vertex = 0; vertex < positions.size(); vertex += 3) {
        offsets[vertex + 1] = positions[vertex] > 0.8F ? 0.5F : 0.0F;
    }
    const std::size_t target = test::GltfFiles::addAccessor(file, offsets, "VEC3", offsets.size() / 3);
    file.document["accessors"][target]["min"] = {0.0F, 0.0F, 0.0F};
    file.document["accessors"][target]["max"] = {0.0F, 0.5F, 0.0F};
    for (core::Json& primitive : file.document["meshes"][0]["primitives"]) {
        primitive["targets"] = {{{"POSITION", target}}};
    }
    save(file);
    ASSERT_EQ(run({"--automatic-levels"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    // clang-format off
    const auto findMoved = [&document, &offsets](std::size_t mesh) {
        std::set<std::uint32_t> moved;
        for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes[mesh].primitives) {
            EXPECT_EQ(primitive.targets.size(), 1U);
            for (const std::uint32_t corner : gltf::AccessorReader3D::readUnsigned(document, *primitive.indices)) {
                if (offsets[corner * 3 + 1] > 0.0F) {
                    moved.insert(corner);
                }
            }
        }
        return moved;
    };
    // clang-format on
    ASSERT_FALSE(document.nodes[0].lods.empty());
    ASSERT_FALSE(findMoved(0).empty());
    for (const std::size_t level : document.nodes[0].lods) {
        EXPECT_EQ(findMoved(*document.nodes[level].mesh), findMoved(0));
    }
}

// A crate of dark boards with hard edges around a light box keeps every board in its levels, since the box would shine through the place of one that is gone, and a level that no board leaves still takes most of the triangles away.
TEST_F(ModelPreparerTest, KeepsEveryLoosePartOfAMeshInItsLevels) {
    save(makeCrate());
    ASSERT_EQ(run({"--automatic-levels"}), 0) << errors.str();

    const gltf::GltfDocument3D document = read();
    const std::vector<std::size_t> levels = countLevels(document);
    ASSERT_GE(levels.size(), 3U);
    EXPECT_LE(levels.back() * 4, levels.front());

    const std::vector<float> positions = gltf::AccessorReader3D::readFloats(document, 0);
    for (const std::size_t level : document.nodes[0].lods) {
        std::set<int> boards;
        for (const std::uint32_t corner : gltf::AccessorReader3D::readUnsigned(document, *document.meshes[*document.nodes[level].mesh].primitives.front().indices)) {
            boards.insert(static_cast<int>(corner / kBoardVertices));
        }
        EXPECT_EQ(boards.size(), static_cast<std::size_t>(kBoards)) << level;
    }
}

TEST_F(ModelPreparerTest, LeavesAModelThatIsWorthNoLevelsByteForByte) {
    // clang-format off
    const auto keeps = [this](const test::GltfFiles::File& file) {
        save(file);
        const std::string before = test::TestFiles::readText(getPath("models/grid.glb"));
        EXPECT_EQ(run({"--automatic-levels"}), 0) << errors.str();
        return test::TestFiles::readText(getPath("models/grid.glb")) == before;
    };
    // clang-format on
    EXPECT_TRUE(keeps(makeBall(8)));

    test::GltfFiles::File leveled = makeBall(16);
    leveled.document["nodes"].push_back({{"name", "Lower"}, {"mesh", 0}});
    leveled.document["nodes"][0]["extensions"]["MSFT_lod"]["ids"] = {2};
    leveled.document["extensionsUsed"] = {"MSFT_lod"};
    EXPECT_TRUE(keeps(leveled));

    // Only the code of an app reads this extension, so the build neither changes nor refuses the file.
    test::GltfFiles::File foreign = makeBall(16);
    foreign.document["extensionsUsed"] = {"ACME_packed"};
    foreign.document["extensionsRequired"] = {"ACME_packed"};
    EXPECT_TRUE(keeps(foreign));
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

    const std::unique_ptr<io::Package> package = io::Package::openFolder(app.getPath());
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
    EXPECT_EQ(tiles.shader->package->getSize(), 7U);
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
