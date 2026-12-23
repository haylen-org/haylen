#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "model/ModelTool.hpp"
#include "support/GltfFiles.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::tools::model {

// Bakes rooms of walls that scatter half of the light, lit by a point light of one candela.
class LightmapBakerTest : public ::testing::Test {
  protected:
    // The light of a surface along its two axes from its first corner, as the runtime reads it.
    struct Lit {
        graphics3d::ModelData3D model;

        [[nodiscard]] const graphics3d::Material3D::Options& getMaterial() const {
            return model.materials[*model.meshes[*model.nodes[0].mesh].materials[0]].options;
        }

        // Answers the four numbers from 0 to 1 that a map of the first mesh holds at a place of a square, each of whose corners has a vertex.
        [[nodiscard]] math::Vec4 readMap(const graphics3d::Material3D::Map& map, std::size_t square, float across, float down) const {
            const graphics3d::ModelData3D::Node& node = model.nodes[0];
            const graphics3d::MeshData3D& mesh = model.meshes[*node.mesh].data;
            const graphics3d::ModelData3D::Material& material = model.materials[*model.meshes[*node.mesh].materials[0]];

            // The triangle that holds the place shares the corner of the diagonal with the other one.
            const std::size_t first = square * 6 + (across + down > 1.0F ? 3 : 0);
            const math::Vec3 shares = across + down > 1.0F ? math::Vec3{across + down - 1.0F, 1.0F - across, 1.0F - down} : math::Vec3{1.0F - across - down, across, down};
            const math::Vec2 place = mesh.uv1[mesh.indices[first]] * shares.x + mesh.uv1[mesh.indices[first + 1]] * shares.y + mesh.uv1[mesh.indices[first + 2]] * shares.z;
            const math::Vec4 scale = node.lightMapPlaces[0];
            const auto column = static_cast<std::size_t>((place.x * scale.z + scale.x) * static_cast<float>(material.maps->width));
            const auto row = static_cast<std::size_t>((place.y * scale.w + scale.y) * static_cast<float>(material.maps->height));
            const std::uint8_t* texel = &material.maps->pixels[(static_cast<std::size_t>(map.layer) * static_cast<std::size_t>(material.maps->height) * static_cast<std::size_t>(material.maps->width) + row * static_cast<std::size_t>(material.maps->width) + column) * 4];
            return {static_cast<float>(texel[0]) / 255.0F, static_cast<float>(texel[1]) / 255.0F, static_cast<float>(texel[2]) / 255.0F, static_cast<float>(texel[3]) / 255.0F};
        }

        // The illuminance that the lightmap holds at the place.
        [[nodiscard]] float read(std::size_t square, float across, float down) const {
            const math::Vec4 texel = readMap(getMaterial().lightMap, square, across, down);
            return texel.x * (texel.w * texel.w * texel.w * texel.w) * getMaterial().lightMapRange;
        }
    };

    // A square of a room with the axes that its texture runs along, whose cross product is its normal.
    struct Square {
        math::Vec3 corner{};
        math::Vec3 across{};
        math::Vec3 down{};
    };

    LightmapBakerTest() {
        app.write("haylen.json", R"({"name": "Lightmap Test", "identifier": "com.haylen.app.lightmap"})");
    }

    // Writes a room of the squares as the mesh of node 0, with the light at the place of node 1.
    void write(const std::vector<Square>& squares, math::Vec3 light) {
        std::vector<float> positions;
        std::vector<float> normals;
        std::vector<std::uint16_t> indices;
        math::Vec3 lowest = squares.front().corner;
        math::Vec3 highest = lowest;
        for (const Square& square : squares) {
            const auto first = static_cast<std::uint16_t>(positions.size() / 3);
            const math::Vec3 normal = math::Vec3::cross(square.across, square.down).getNormalized();
            for (const math::Vec3& corner : {square.corner, square.corner + square.across, square.corner + square.down, square.corner + square.across + square.down}) {
                lowest = {std::min(lowest.x, corner.x), std::min(lowest.y, corner.y), std::min(lowest.z, corner.z)};
                highest = {std::max(highest.x, corner.x), std::max(highest.y, corner.y), std::max(highest.z, corner.z)};
                positions.insert(positions.end(), {corner.x, corner.y, corner.z});
                normals.insert(normals.end(), {normal.x, normal.y, normal.z});
            }

            for (const int corner : {0, 1, 2, 3, 2, 1}) {
                indices.push_back(static_cast<std::uint16_t>(first + corner));
            }
        }

        test::GltfFiles::File file;
        file.document = {{"asset", {{"version", "2.0"}}}, {"scene", 0}, {"scenes", {{{"nodes", {0, 1}}}}}, {"extensionsUsed", {"KHR_lights_punctual"}}};
        file.document["extensions"]["KHR_lights_punctual"]["lights"] = {{{"type", "point"}, {"intensity", 1.0}}};
        file.document["nodes"] = {{{"name", "Room"}, {"mesh", 0}}, {{"name", "Lamp"}, {"translation", {light.x, light.y, light.z}}, {"extensions", {{"KHR_lights_punctual", {{"light", 0}}}}}}};
        file.document["materials"] = {{{"pbrMetallicRoughness", {{"baseColorFactor", {0.5, 0.5, 0.5, 1.0}}, {"metallicFactor", 0.0}}}}};
        const std::size_t position = test::GltfFiles::addAccessor(file, positions, "VEC3", positions.size() / 3);
        file.document["accessors"][position]["min"] = {lowest.x, lowest.y, lowest.z};
        file.document["accessors"][position]["max"] = {highest.x, highest.y, highest.z};
        const std::size_t normal = test::GltfFiles::addAccessor(file, normals, "VEC3", normals.size() / 3);
        const std::uint32_t offset = test::GltfFiles::append(file.binary, indices);
        file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", indices.size() * 2}});
        file.document["accessors"].push_back({{"bufferView", file.document["bufferViews"].size() - 1}, {"componentType", 5123}, {"count", indices.size()}, {"type", "SCALAR"}});
        file.document["meshes"] = {{{"primitives", {{{"attributes", {{"POSITION", position}, {"NORMAL", normal}}}, {"indices", file.document["accessors"].size() - 1}, {"material", 0}}}}}};
        file.document["buffers"] = {{{"byteLength", file.binary.size()}}};
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
        app.write("content/models/room.glb", std::string(glb.begin(), glb.end()));
    }

    int run(std::string_view target, const std::vector<std::string>& options) {
        std::vector<std::string> arguments{"lightmaps", "--app", app.getPath().generic_string(), "--model", "models/room.glb", "--output", std::string(target)};
        arguments.insert(arguments.end(), options.begin(), options.end());
        output.str("");
        errors.str("");
        return ModelTool(output, errors).run(arguments);
    }

    [[nodiscard]] Lit read(std::string_view model) const {
        const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
        return {.model = graphics3d::ModelData3D::fromGltf(gltf::Reader::read(*package, model), {}, graphics::ImageDecoders{}, {})};
    }

    [[nodiscard]] std::string readFile(std::string_view model) const {
        std::ifstream stream(app.getPath() / "content" / model, std::ios::binary);
        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    test::TemporaryDirectory app;
    std::ostringstream output;
    std::ostringstream errors;
};

// The walls of a closed room take all the light of its lamp, `4 * pi` lumens, and what each bounce scatters, so walls of 24 square meters that scatter half of it hold twice the light that reaches them first.
TEST_F(LightmapBakerTest, KeepsTheLightOfAClosedRoom) {
    const std::vector<Square> walls{
        {.corner = {-1.0F, -1.0F, -1.0F}, .across = {0.0F, 0.0F, 2.0F}, .down = {2.0F, 0.0F, 0.0F}}, {.corner = {-1.0F, 1.0F, -1.0F}, .across = {2.0F, 0.0F, 0.0F}, .down = {0.0F, 0.0F, 2.0F}}, {.corner = {-1.0F, -1.0F, -1.0F}, .across = {2.0F, 0.0F, 0.0F}, .down = {0.0F, 2.0F, 0.0F}}, {.corner = {-1.0F, -1.0F, 1.0F}, .across = {0.0F, 2.0F, 0.0F}, .down = {2.0F, 0.0F, 0.0F}}, {.corner = {-1.0F, -1.0F, -1.0F}, .across = {0.0F, 2.0F, 0.0F}, .down = {0.0F, 0.0F, 2.0F}}, {.corner = {1.0F, -1.0F, -1.0F}, .across = {0.0F, 0.0F, 2.0F}, .down = {0.0F, 2.0F, 0.0F}},
    };
    write(walls, {0.2F, 0.1F, -0.1F});
    const std::string source = readFile("models/room.glb");
    for (const auto& [bounces, factor] : {std::pair{"0", 1.0F}, std::pair{"16", 2.0F}}) {
        ASSERT_EQ(run("models/lit.glb", {"--bounces", bounces}), 0) << errors.str();
        const Lit lit = read("models/lit.glb");
        ASSERT_FALSE(lit.model.nodes[1].light) << "The lamp lights the room again beside its lightmap.";
        float sum = 0.0F;
        int count = 0;
        for (std::size_t wall = 0; wall < walls.size(); ++wall) {
            for (float across = 0.0125F; across < 1.0F; across += 0.025F) {
                for (float down = 0.0125F; down < 1.0F; down += 0.025F) {
                    sum += lit.read(wall, across, down);
                    ++count;
                }
            }
        }

        const float expected = 4.0F * std::numbers::pi_v<float> / 24.0F * factor;
        EXPECT_NEAR(sum / static_cast<float>(count), expected, expected * 0.02F) << "With " << bounces << " bounces.";
    }

    EXPECT_EQ(readFile("models/room.glb"), source);
}

// Two squares side by side make one floor, whose light runs on across the edge between their charts and falls with the square of the distance and the slant of the light.
TEST_F(LightmapBakerTest, RunsOnAcrossTheEdgeBetweenTwoCharts) {
    write({{.corner = {-2.0F, 0.0F, -1.0F}, .across = {0.0F, 0.0F, 2.0F}, .down = {2.0F, 0.0F, 0.0F}}, {.corner = {0.0F, 0.0F, -1.0F}, .across = {0.0F, 0.0F, 2.0F}, .down = {2.0F, 0.0F, 0.0F}}}, {0.3F, 1.0F, 0.0F});
    ASSERT_EQ(run("models/lit.glb", {"--density", "32"}), 0) << errors.str();
    const Lit lit = read("models/lit.glb");
    for (float across = 0.05F; across < 1.0F; across += 0.05F) {
        const float left = lit.read(0, across, 0.995F);
        const float right = lit.read(1, across, 0.005F);
        EXPECT_NEAR(left, right, right * 0.03F) << across;
    }

    // The point under the light takes one candela from one meter away.
    EXPECT_NEAR(lit.read(1, 0.5F, 0.15F), 1.0F, 0.02F);
    EXPECT_NEAR(lit.read(0, 0.5F, 0.35F), 0.1489F, 0.005F);
}

// A mixed lamp stays in the file and names the channel that holds its shadows, and the lightmap keeps none of its own light, only what bounces.
TEST_F(LightmapBakerTest, KeepsAMixedLightWithTheShadowsOfItsChannel) {
    write({{.corner = {-2.0F, 0.0F, -2.0F}, .across = {0.0F, 0.0F, 4.0F}, .down = {4.0F, 0.0F, 0.0F}}, {.corner = {-2.0F, 1.0F, -2.0F}, .across = {0.0F, 0.0F, 4.0F}, .down = {2.0F, 0.0F, 0.0F}}}, {0.0F, 2.0F, 0.0F});
    ASSERT_EQ(run("models/lit.glb", {"--mixed", "Lamp", "--bounces", "0"}), 0) << errors.str();
    EXPECT_NE(output.str().find("Baked the shadows and the bounced light of 1 mixed lights."), std::string::npos) << output.str();
    const Lit lit = read("models/lit.glb");
    ASSERT_TRUE(lit.model.nodes[1].light);
    EXPECT_EQ(lit.model.nodes[1].light->shadowMask, lighting3d::Light3D::ShadowMask::Red);
    ASSERT_GE(lit.getMaterial().shadowMask.layer, 0);

    // The board over the left half of the floor ends right under the lamp.
    for (const float across : {0.2F, 0.5F, 0.8F}) {
        EXPECT_NEAR(lit.readMap(lit.getMaterial().shadowMask, 0, across, 0.3F).x, 0.0F, 0.01F) << across;
        EXPECT_NEAR(lit.readMap(lit.getMaterial().shadowMask, 0, across, 0.7F).x, 1.0F, 0.01F) << across;
        EXPECT_NEAR(lit.read(0, across, 0.7F), 0.0F, 0.001F) << across;
    }
}

// The direction of the light of one lamp points at it from every point of the floor, along the texture coordinates of the lightmap, up them and along the normal.
TEST_F(LightmapBakerTest, KeepsWhereTheLightComesFrom) {
    const Square floor{.corner = {-2.0F, 0.0F, -2.0F}, .across = {0.0F, 0.0F, 4.0F}, .down = {4.0F, 0.0F, 0.0F}};
    const math::Vec3 lamp{0.3F, 1.0F, -0.4F};
    write({floor}, lamp);
    ASSERT_EQ(run("models/lit.glb", {"--directional", "--bounces", "0"}), 0) << errors.str();
    const Lit lit = read("models/lit.glb");
    ASSERT_GE(lit.getMaterial().lightMapDirection.layer, 0);

    const std::vector<math::Vec2>& places = lit.model.meshes[0].data.uv1;
    const std::vector<std::uint32_t>& corners = lit.model.meshes[0].data.indices;
    const math::Vec2 alongAcross = places[corners[1]] - places[corners[0]];
    const math::Vec2 alongDown = places[corners[2]] - places[corners[0]];
    const math::Vec3 grows = (floor.across * alongAcross.x + floor.down * alongDown.x).getNormalized();
    const math::Vec3 rises = (floor.across * alongAcross.y + floor.down * alongDown.y).getNormalized() * -1.0F;
    for (const math::Vec2& place : {math::Vec2{0.2F, 0.3F}, math::Vec2{0.7F, 0.25F}, math::Vec2{0.4F, 0.8F}}) {
        const math::Vec3 toward = (lamp - (floor.corner + floor.across * place.x + floor.down * place.y)).getNormalized();
        const math::Vec4 texel = lit.readMap(lit.getMaterial().lightMapDirection, 0, place.x, place.y);
        EXPECT_NEAR(texel.x * 2.0F - 1.0F, math::Vec3::dot(toward, grows), 0.03F) << place.x;
        EXPECT_NEAR(texel.y * 2.0F - 1.0F, math::Vec3::dot(toward, rises), 0.03F) << place.x;
        EXPECT_NEAR(texel.z * 2.0F - 1.0F, toward.y, 0.03F) << place.x;
    }
}

TEST_F(LightmapBakerTest, WritesTheSameBytesOnAnyCountOfThreads) {
    write({{.corner = {-1.0F, 0.0F, -1.0F}, .across = {0.0F, 0.0F, 2.0F}, .down = {2.0F, 0.0F, 0.0F}}, {.corner = {-1.0F, 0.0F, -1.0F}, .across = {2.0F, 0.0F, 0.0F}, .down = {0.0F, 2.0F, 0.0F}}}, {0.0F, 1.0F, 0.0F});
    ASSERT_EQ(run("models/one.glb", {"--threads", "1", "--sky-color", "#87B5E0", "--directional"}), 0) << errors.str();
    ASSERT_EQ(run("models/many.glb", {"--threads", "7", "--sky-color", "#87B5E0", "--directional"}), 0) << errors.str();
    EXPECT_TRUE(readFile("models/one.glb") == readFile("models/many.glb"));

    // A lit scene lost the lights that it was baked from, so it bakes no more.
    std::filesystem::copy_file(app.getPath() / "content/models/one.glb", app.getPath() / "content/models/room.glb", std::filesystem::copy_options::overwrite_existing);
    EXPECT_EQ(run("models/again.glb", {}), 1);
    EXPECT_NE(errors.str().find("holds lightmaps already"), std::string::npos) << errors.str();
}

} // namespace haylen::tools::model
