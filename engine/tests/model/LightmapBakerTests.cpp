#include <gtest/gtest.h>

#include <algorithm>
#include <array>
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

#include "3d/graphics/GltfEnvironment3D.hpp"
#include "graphics/ExrWriter.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Quat.hpp"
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

    // The six walls of a cube around the origin, that far from it, which face its middle or away from it.
    [[nodiscard]] static std::vector<Square> makeWalls(float reach, bool inward) {
        std::vector<Square> walls;
        for (const math::Vec3& axis : {math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{0.0F, 0.0F, 1.0F}}) {
            const math::Vec3 across = math::Vec3{axis.y, axis.z, axis.x} * (2.0F * reach);
            const math::Vec3 down = math::Vec3{axis.z, axis.x, axis.y} * (2.0F * reach);
            for (const float side : {-1.0F, 1.0F}) {
                const math::Vec3 corner = axis * (side * reach) - (across + down) * 0.5F;
                const bool along = inward == (side > 0.0F);
                walls.push_back({.corner = corner, .across = along ? across : down, .down = along ? down : across});
            }
        }

        return walls;
    }

    // Writes a room of the squares as the mesh of node 0, with the light at the place of node 1. The squares give off light of the glow, and the rotation turns the node of the room. The places, a corner and a size for each square, are both sets of texture coordinates of the file.
    void write(const std::vector<Square>& squares, math::Vec3 light, float glow = 0.0F, const math::Quat& rotation = math::Quat::identity(), const std::vector<math::Vec4>& places = {}) {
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
        file.document["nodes"] = {{{"name", "Room"}, {"mesh", 0}, {"rotation", {rotation.x, rotation.y, rotation.z, rotation.w}}}, {{"name", "Lamp"}, {"translation", {light.x, light.y, light.z}}, {"extensions", {{"KHR_lights_punctual", {{"light", 0}}}}}}};
        file.document["materials"] = {{{"pbrMetallicRoughness", {{"baseColorFactor", {0.5, 0.5, 0.5, 1.0}}, {"metallicFactor", 0.0}}}, {"emissiveFactor", {glow, glow, glow}}}};
        const std::size_t position = test::GltfFiles::addAccessor(file, positions, "VEC3", positions.size() / 3);
        file.document["accessors"][position]["min"] = {lowest.x, lowest.y, lowest.z};
        file.document["accessors"][position]["max"] = {highest.x, highest.y, highest.z};
        const std::size_t normal = test::GltfFiles::addAccessor(file, normals, "VEC3", normals.size() / 3);
        const std::uint32_t offset = test::GltfFiles::append(file.binary, indices);
        file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", indices.size() * 2}});
        file.document["accessors"].push_back({{"bufferView", file.document["bufferViews"].size() - 1}, {"componentType", 5123}, {"count", indices.size()}, {"type", "SCALAR"}});
        file.document["meshes"] = {{{"primitives", {{{"attributes", {{"POSITION", position}, {"NORMAL", normal}}}, {"indices", file.document["accessors"].size() - 1}, {"material", 0}}}}}};
        if (!places.empty()) {
            std::vector<float> coordinates;
            for (const math::Vec4& place : places) {
                coordinates.insert(coordinates.end(), {place.x, place.y, place.x + place.z, place.y, place.x, place.y + place.w, place.x + place.z, place.y + place.w});
            }

            const std::size_t second = test::GltfFiles::addAccessor(file, coordinates, "VEC2", coordinates.size() / 2);
            file.document["meshes"][0]["primitives"][0]["attributes"].update({{"TEXCOORD_0", second}, {"TEXCOORD_1", second}});
        }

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
        return {.model = graphics3d::ModelData3D::fromGltf(gltf::GltfReader3D::read(*package, model), {}, graphics::ImageDecoders{}, {})};
    }

    // The light of the six faces of the one reflection probe of a baked file, four numbers a pixel, times its intensity.
    [[nodiscard]] std::array<std::vector<float>, 6> readReflection(std::string_view model) const {
        const std::unique_ptr<io::Package> package = io::Package::openDirectory(app.getPath());
        const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*package, model);
        const gltf::GltfNode3D::ReflectionProbe& probe = document.nodes.back().reflectionProbe.value();
        std::array<std::vector<float>, 6> faces;
        for (std::size_t face = 0; face < faces.size(); ++face) {
            faces[face] = graphics3d::GltfEnvironment3D::readFaceLight(document, graphics::ImageDecoders{}, probe.faces[face], probe.resolution);
            std::ranges::for_each(faces[face], [&probe](float& value) { value *= probe.intensity; });
        }

        return faces;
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
    const std::vector<Square> walls = makeWalls(1.0F, true);
    write(walls, {0.2F, 0.1F, -0.1F});
    const std::string source = readFile("models/room.glb");
    for (const auto& [bounces, factor] : {std::pair{"0", 1.0F}, std::pair{"16", 2.0F}}) {
        ASSERT_EQ(run("models/lit.glb", {"--density", "8", "--samples", "64", "--bounces", bounces}), 0) << errors.str();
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

// A floor under a sky that gives one unit of light from everywhere takes `pi` of it, whichever format holds the panorama.
TEST_F(LightmapBakerTest, LightsAFloorWithAPanoramaOfAnOpenExrFileAndRefusesATexture) {
    write({{.corner = {-1.0F, 0.0F, -1.0F}, .across = {0.0F, 0.0F, 2.0F}, .down = {2.0F, 0.0F, 0.0F}}}, {0.0F, -1.0F, 0.0F});
    const std::vector<float> light(std::size_t{8} * 4 * 4, 1.0F);
    const std::vector<std::uint8_t> panorama = graphics::ExrWriter::write(8, 4, light, graphics::ExrWriter::Precision::Half);
    app.write("content/skies/noon.exr", std::string(panorama.begin(), panorama.end()));
    ASSERT_EQ(run("models/lit.glb", {"--density", "4", "--samples", "64", "--sky", "skies/noon.exr"}), 0) << errors.str();
    EXPECT_NEAR(read("models/lit.glb").read(0, 0.5F, 0.5F), std::numbers::pi_v<float>, 0.05F);

    app.write("content/skies/noon.ktx2", std::string("\xABKTX 20\xBB\r\n\x1A\n", 12));
    EXPECT_EQ(run("models/lit.glb", {"--sky", "skies/noon.ktx2"}), 1);
    EXPECT_EQ(errors.str(), "Error: The sky \"skies/noon.ktx2\" is a KTX2 texture, whose pixels only the GPU reads. Name the image that the texture was made from, such as a \".hdr\" or an \".exr\" file.\n");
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

// A floor under the lamp and the ceiling of the room below it touch in the coordinates of the file, in the middle of a texel, so the ceiling would take the light of the floor along that edge.
TEST_F(LightmapBakerTest, KeepsPartsApartThatTouchInTheCoordinatesOfTheFile) {
    static constexpr float kSide = 2.03F;
    const Square floor{.corner = {-1.0F, 0.0F, -1.0F}, .across = {0.0F, 0.0F, kSide}, .down = {kSide, 0.0F, 0.0F}};
    const Square ceiling{.corner = {-1.0F, -0.5F, -1.0F}, .across = {kSide, 0.0F, 0.0F}, .down = {0.0F, 0.0F, kSide}};
    write({floor, ceiling}, {0.0F, 1.0F, 0.0F}, 0.0F, math::Quat::identity(), {{0.0F, 0.0F, 0.5F, 1.0F}, {0.5F, 0.0F, 0.5F, 1.0F}});
    ASSERT_EQ(run("models/lit.glb", {"--bounces", "0"}), 0) << errors.str();
    const Lit lit = read("models/lit.glb");
    EXPECT_GT(lit.read(0, 0.995F, 0.5F), 0.2F);
    for (const float down : {0.2F, 0.5F, 0.8F}) {
        EXPECT_EQ(lit.read(1, 0.005F, down), 0.0F) << down;
    }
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

// Every direction in a closed room whose walls glow and scatter half of the light shows twice the glow, wherever the eye stands. The faces of the box are the walls that the room shows, not the outside of them.
TEST_F(LightmapBakerTest, BakesTheLightOfARoomForWhatMovesInIt) {
    std::vector<Square> squares = makeWalls(1.5F, true);
    const std::vector<Square> outside = makeWalls(1.8F, false);
    squares.insert(squares.end(), outside.begin(), outside.end());
    write(squares, {0.2F, 0.1F, -0.1F}, 0.25F);
    ASSERT_EQ(run("models/lit.glb", {"--density", "1", "--samples", "256", "--bounces", "16", "--real-time", "Lamp", "--light-probes", "--reflection-probes", "--probe-resolution", "16", "--room", "Room"}), 0) << errors.str();
    EXPECT_NE(output.str().find("Baked 3 by 3 by 3 light probes in the room \"Room\", a box of 3.0 by 3.0 by 3.0 meters."), std::string::npos) << output.str();
    const Lit lit = read("models/lit.glb");
    ASSERT_EQ(lit.model.nodes.size(), 4U);
    ASSERT_TRUE(lit.model.nodes[2].lightProbes);
    const lighting3d::LightProbes3D& probes = lit.model.nodes[2].lightProbes->probes.value();
    EXPECT_EQ(std::ranges::count(probes.getWeights(), 1.0F), 27);
    float sum = 0.0F;
    for (const lighting3d::LightHarmonics3D& probe : probes.getHarmonics()) {
        for (const math::Vec3& normal : {math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.0F, -1.0F, 0.0F}, math::Vec3{0.0F, 0.0F, 1.0F}}) {
            const float illuminance = probe.getIlluminance(normal).y;
            EXPECT_NEAR(illuminance, std::numbers::pi_v<float> * 0.5F, 0.1F);
            sum += illuminance;
        }
    }

    EXPECT_NEAR(sum / (27.0F * 3.0F), std::numbers::pi_v<float> * 0.5F, 0.01F);

    for (const std::vector<float>& face : readReflection("models/lit.glb")) {
        for (std::size_t pixel = 0; pixel < face.size(); pixel += 4) {
            ASSERT_NEAR(face[pixel], 0.5F, 0.02F) << pixel / 4;
        }
    }

    // A large window through both sheets of the last wall leaves the box where the walls stand.
    for (const std::size_t wall : {11U, 5U}) {
        const Square whole = squares[wall];
        squares.erase(squares.begin() + static_cast<std::ptrdiff_t>(wall));
        for (const auto& [across, down, width, height] : {std::array{0.0F, 0.0F, 1.0F, 0.25F}, std::array{0.0F, 0.75F, 1.0F, 0.25F}, std::array{0.0F, 0.25F, 0.25F, 0.5F}, std::array{0.75F, 0.25F, 0.25F, 0.5F}}) {
            squares.push_back({.corner = whole.corner + whole.across * across + whole.down * down, .across = whole.across * width, .down = whole.down * height});
        }
    }

    // The app draws the direct light of a mixed lamp on what moves, so the probes leave it out.
    write(squares, {0.2F, 0.1F, -0.1F});
    ASSERT_EQ(run("models/mixed.glb", {"--density", "1", "--samples", "64", "--bounces", "0", "--mixed", "Lamp", "--light-probes", "--room", "Room"}), 0) << errors.str();
    EXPECT_NE(output.str().find("light probes in the room \"Room\", a box of 3.0 by 3.0 by 3.0 meters."), std::string::npos) << output.str();
    EXPECT_EQ(read("models/mixed.glb").model.nodes[2].lightProbes->probes->getHarmonics()[0], lighting3d::LightHarmonics3D{});
}

// A glowing board stands up and to the right of the middle of each face, as a camera inside a turned room sees it, so a face that is turned, mirrored or swapped shows it elsewhere.
TEST_F(LightmapBakerTest, ShowsEachSideOfARoomInItsFaceOfTheReflection) {
    struct View {
        math::Vec3 forward{};
        math::Vec3 up{};
    };

    const std::array<View, 6> views{{{{1.0F, 0.0F, 0.0F}, math::Vec3::up()}, {{-1.0F, 0.0F, 0.0F}, math::Vec3::up()}, {{0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, -1.0F}}, {{0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}}, {{0.0F, 0.0F, 1.0F}, math::Vec3::up()}, {{0.0F, 0.0F, -1.0F}, math::Vec3::up()}}};
    std::vector<Square> boards;
    for (const auto& [forward, up] : views) {
        const math::Vec3 right = math::Vec3::cross(forward, up);
        boards.push_back({.corner = forward * 2.0F + right * 0.6F + up * 0.6F, .across = right * 0.8F, .down = up * 0.8F});
    }

    write(boards, {}, 1.0F, math::Quat::fromAxisAngle({1.0F, 2.0F, 3.0F}, 0.7F));
    ASSERT_EQ(run("models/lit.glb", {"--density", "1", "--samples", "64", "--bounces", "0", "--real-time", "Lamp", "--reflection-probes", "--probe-resolution", "16", "--room", "Room"}), 0) << errors.str();
    const std::array<std::vector<float>, 6> faces = readReflection("models/lit.glb");
    for (std::size_t face = 0; face < faces.size(); ++face) {
        for (const std::size_t row : {4U, 11U}) {
            for (const std::size_t column : {4U, 11U}) {
                EXPECT_EQ(faces[face][(row * 16 + column) * 4] > 0.5F, row == 4U && column == 11U) << "Face " << face << ", row " << row << ", column " << column;
            }
        }
    }
}

TEST_F(LightmapBakerTest, WritesTheSameBytesOnAnyCountOfThreads) {
    write({{.corner = {-1.0F, 0.0F, -1.0F}, .across = {0.0F, 0.0F, 2.0F}, .down = {2.0F, 0.0F, 0.0F}}, {.corner = {-1.0F, 0.0F, -1.0F}, .across = {2.0F, 0.0F, 0.0F}, .down = {0.0F, 2.0F, 0.0F}}}, {0.0F, 1.0F, 0.0F});
    ASSERT_EQ(run("models/one.glb", {"--threads", "1", "--density", "8", "--samples", "64", "--sky-color", "#87B5E0", "--directional", "--light-probes", "--reflection-probes", "--probe-resolution", "16"}), 0) << errors.str();
    ASSERT_EQ(run("models/many.glb", {"--threads", "7", "--density", "8", "--samples", "64", "--sky-color", "#87B5E0", "--directional", "--light-probes", "--reflection-probes", "--probe-resolution", "16"}), 0) << errors.str();
    EXPECT_TRUE(readFile("models/one.glb") == readFile("models/many.glb"));

    // A lit scene lost the lights that it was baked from, so it bakes no more.
    std::filesystem::copy_file(app.getPath() / "content/models/one.glb", app.getPath() / "content/models/room.glb", std::filesystem::copy_options::overwrite_existing);
    EXPECT_EQ(run("models/again.glb", {}), 1);
    EXPECT_NE(errors.str().find("holds lightmaps already"), std::string::npos) << errors.str();
}

} // namespace haylen::tools::model
