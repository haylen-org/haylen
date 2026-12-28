#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "gpu/support/ViewCapture3D.hpp"
#include "haylen/3d/graphics/AmbientOcclusion3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DepthOfField3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/MotionBlur3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ScreenGlobalIllumination3D.hpp"
#include "haylen/3d/graphics/ScreenReflections3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/3d/terrain/TerrainSurface3D.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/TileOrientation3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/DrawingScene.hpp"

namespace haylen::gpu {

// Draws reference scenes with the 3D renderer of a real engine on the device of each graphics API, through a capture into a render target, and compares them with the references of `engine/tests/data/gpu/3d/`, which hold for every API: the materials of glTF files and every file of the core of glTF, lamps, shadows, bloom, the curves of tone mapping, the light of a view in floats, cut and hashed alpha, weighted transparency, the frames of temporal antialiasing and of the reflections of the screen, subpixel morphological antialiasing, the layers and the levels of detail of a terrain, the frames of particles, the blur of motion and of a lens, the flares of a lens, the shafts of light of a lamp, a panorama around the camera, the occlusion and the bounced light of the screen, water over a bed, a meadow in the wind, and flat colors and the tiles of a map that match exactly. Every view keeps its light in half floats with one sample, so every device draws the same pixels, and each case names how far a device may draw apart from its reference and why.
class GpuRenderer3DReferenceTest : public test::Renderer3DFixture {
  protected:
    static constexpr int kLargeSize = 128;

    // The frames that a view draws before a case reads the effects whose history gathers samples over the frames.
    static constexpr int kSettleFrames = 24;

    // The frames of a sequence that a case reads, each from a fresh engine, the first two and the last of the frames that settle the history.
    static constexpr std::array<int, 3> kSequenceFrames{1, 2, kSettleFrames};

    // The moment in seconds that the clips of the glTF files hold, where every track lies between two of its keys.
    static constexpr float kHeldTime = 0.75F;

    // The texels along each side of the layers of the ground of a terrain.
    static constexpr int kGroundTexels = 8;

    // The base color of the lit surfaces, an sRGB gray of 0.5, which is about 0.214 in linear light.
    static constexpr math::Color kGray{.r = 0.5F, .g = 0.5F, .b = 0.5F, .a = 1.0F};

    // A rectangle from its lower left corner with the width and height, which face the camera, with texture coordinates that grow to the right and down.
    [[nodiscard]] graphics3d::Mesh3D makeRectangle(float left, float bottom, float width, float height) {
        graphics3d::MeshData3D data;
        data.positions = {{left, bottom, 0.0F}, {left + width, bottom, 0.0F}, {left + width, bottom + height, 0.0F}, {left, bottom + height, 0.0F}};
        data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        data.indices = {0, 1, 2, 0, 2, 3};
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    }

    // A cube of the size without normals, which a lit material draws with the normal of each face.
    [[nodiscard]] graphics3d::Mesh3D makeCube(float side) {
        const float half = side * 0.5F;
        graphics3d::MeshData3D data;
        data.positions = {{-half, -half, -half}, {half, -half, -half}, {half, half, -half}, {-half, half, -half}, {-half, -half, half}, {half, -half, half}, {half, half, half}, {-half, half, half}};
        data.indices = {4, 5, 6, 4, 6, 7, 1, 0, 3, 1, 3, 2, 5, 1, 2, 5, 2, 6, 0, 4, 7, 0, 7, 3, 7, 6, 2, 7, 2, 3, 0, 1, 5, 0, 5, 4};
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    }

    // A floor of 40 meters at the height 0 that faces up.
    [[nodiscard]] graphics3d::Mesh3D makeFloor() {
        graphics3d::MeshData3D data;
        data.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
        data.normals.assign(4, {0.0F, 1.0F, 0.0F});
        data.indices = {0, 1, 2, 0, 2, 3};
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    }

    void addUnlit(const graphics3d::Mesh3D& mesh, const math::Mat4& transform, math::Color color, graphics3d::Material3D::AlphaMode mode = graphics3d::Material3D::AlphaMode::Opaque) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = color, .alphaMode = mode});
        static_cast<void>(world->add({.mesh = mesh, .materials = {material}, .transform = transform}));
    }

    void addLit(const graphics3d::Mesh3D& mesh, const math::Mat4& transform) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F});
        static_cast<void>(world->add({.mesh = mesh, .materials = {material}, .transform = transform}));
    }

    // A square that glows by the color at the strength, without a light.
    void addGlow(const graphics3d::Mesh3D& mesh, math::Vec3 position, std::uint32_t color, float strength) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = math::Color::fromHex(color), .emissiveStrength = strength});
        static_cast<void>(world->add({.mesh = mesh, .materials = {material}, .transform = placedAt(position)}));
    }

    // Loads the glTF file as the asset `model3d` and places its model in the world of nodes. Its textures take one sample of anisotropic filtering, since devices take different counts of samples by default.
    nodes3d::Node3D addModel(nodes::World& nodes, std::string_view name, std::span<const std::uint8_t> bytes, const nodes3d::NodeProperties3D& placement = {}) {
        const std::string file(name);
        fixture->package().setFile("content/" + file, std::vector<std::uint8_t>(bytes.begin(), bytes.end()));
        const auto model = fixture->engine().getAssets().load<graphics3d::Model3D>("model3d", file, core::Json{{"anisotropy", 1}});
        const nodes3d::Node3D root = fixture->engine().getService<graphics3d::Graphics3DPlugin>().instantiate(model, *nodes.getTree<nodes3d::NodeTree3D>(), {}, placement);
        if (!model.getClips().empty()) {
            test::ViewCapture3D::holdClip(*fixture, root, *model.getClips().front(), kHeldTime);
        }

        return root;
    }

    // Makes a world of nodes whose render world the view draws in place of the one of the fixture.
    [[nodiscard]] std::shared_ptr<nodes::World> makeNodes() {
        const std::shared_ptr<nodes::World> nodes = fixture->engine().getService<nodes::NodesPlugin>().createWorld();
        world = fixture->engine().getService<graphics3d::Graphics3DPlugin>().getRenderWorld(*nodes);
        return nodes;
    }

    // Compares the image of the frame of the view with its reference `3d/<name>`.
    void expectScene(std::string_view name, test::ImageComparison::Tolerance tolerance, int frame = 3) {
        test::ImageComparison::expectReference(readScene(frame), std::format("3d/{}", name), tolerance);
    }

    // Looks straight at the plane of x and y through an orthographic view of 8 meters, so a meter spans 8 pixels and a corner at a whole meter lies on the corner of a pixel.
    void lookFlat() {
        camera.projection = graphics3d::Camera3D::Projection::Orthographic;
        camera.orthographicSize = 8.0F;
    }

    // Paints the pixels that a rectangle of whole meters from its lower left corner covers in the view of `lookFlat`.
    static void paint(graphics::Image& image, int left, int bottom, int width, int height, math::Color color) {
        constexpr int kMeter = kSize / 8;
        for (int y = kSize / 2 - (bottom + height) * kMeter; y < kSize / 2 - bottom * kMeter; ++y) {
            for (int x = kSize / 2 + left * kMeter; x < kSize / 2 + (left + width) * kMeter; ++x) {
                image.setPixel(x, y, color);
            }
        }
    }

    // Expects the view to draw every pixel of the image as it is.
    void expectPixels(const graphics::Image& expected, std::string_view what) {
        const test::ImageComparison::Result result = test::ImageComparison::compare(readScene(3), expected, test::ImageComparison::kExact.channel);
        EXPECT_EQ(result.differing, 0) << what << " differs from its pixels by up to " << result.largest << " of 255.";
    }

    // The white triangle whose sloped edges the cases of antialiasing smooth. Its edges run at slopes of -1/2, 3 and -1 in the pixels of the view, placed so that the center of every pixel lies at least 0.09 pixels from every edge under each of the 8 jitters. A GPU snaps each vertex to its grid of subpixels, which the Vulkan spec lets be as coarse as a sixteenth of a pixel, so an edge moves by less than 0.045 pixels and every GPU covers the same pixels.
    void addSlopedTriangle() {
        graphics3d::MeshData3D data;
        data.positions = {{-1.861790F, -0.303676F, 0.0F}, {-1.367202F, -1.787440F, 0.0F}, {2.094915F, 1.674677F, 0.0F}};
        data.indices = {0, 1, 2};
        addUnlit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data), math::Mat4::identity(), math::Color::white());
    }

    // A sun from the upper left and the front with a dim sky, which show the turns of a surface by its light.
    void addDaylight() {
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.6F, -1.0F, -0.5F}.getNormalized()}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 0.5F}));
    }

    // A polished floor of white metal with a glowing red box on it, seen from above and in front, whose reflection the reflections of the screen find in the floor.
    void addMirrorScene() {
        useSize(kLargeSize);
        const graphics3d::Material3D mirror = graphics3d::Material3D::create({.baseColor = math::Color::white(), .metallic = 1.0F, .roughness = 0.0F});
        static_cast<void>(world->add({.mesh = makeFloor(), .materials = {mirror}}));
        addUnlit(makeCube(1.0F), placedAt({0.0F, 0.5F, -2.0F}), {1.0F, 0.0F, 0.0F, 1.0F});
        camera.position = {0.0F, 1.0F, 2.0F};
        camera.lookAt({0.0F, 0.0F, -1.0F});
    }

    // A square grid of the cells, which lies flat at the height 0 and faces up, so the waves of the water of the engine move its vertices.
    [[nodiscard]] graphics3d::Mesh3D makeGrid(std::uint32_t cells, float side) {
        graphics3d::MeshData3D data;
        const float step = side / static_cast<float>(cells);
        for (std::uint32_t row = 0; row <= cells; ++row) {
            for (std::uint32_t column = 0; column <= cells; ++column) {
                data.positions.push_back({static_cast<float>(column) * step - side * 0.5F, 0.0F, static_cast<float>(row) * step - side * 0.5F});
            }
        }

        for (std::uint32_t row = 0; row < cells; ++row) {
            for (std::uint32_t column = 0; column < cells; ++column) {
                const std::uint32_t corner = row * (cells + 1) + column;
                const std::uint32_t below = corner + cells + 1;
                data.indices.insert(data.indices.end(), {corner, below, corner + 1, corner + 1, below, below + 1});
            }
        }

        data.normals.assign(data.positions.size(), {0.0F, 1.0F, 0.0F});
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    }

    // The two layers of a ground, 8 texels on a side: a checker of low grass in two greens and four raised stones between dark joints, with the height of each texel in its alpha.
    [[nodiscard]] graphics::Texture makeGroundColors() {
        std::vector<std::array<std::uint8_t, 4>> texels;
        for (int y = 0; y < kGroundTexels; ++y) {
            for (int x = 0; x < kGroundTexels; ++x) {
                texels.push_back((x + y) % 2 == 0 ? std::array<std::uint8_t, 4>{64, 120, 40, 60} : std::array<std::uint8_t, 4>{90, 150, 56, 90});
            }
        }

        for (int y = 0; y < kGroundTexels; ++y) {
            for (int x = 0; x < kGroundTexels; ++x) {
                texels.push_back(x % 4 == 0 || y % 4 == 0 ? std::array<std::uint8_t, 4>{70, 62, 54, 0} : std::array<std::uint8_t, 4>{168, 160, 148, 255});
            }
        }

        return makeGroundLayers(texels, graphics::Texture::ColorSpace::Srgb);
    }

    // The normals of the layers of `makeGroundColors`: flat grass and stones that lean away from their middles. The green of a normal points up the image, against the rows.
    [[nodiscard]] graphics::Texture makeGroundNormals() {
        constexpr std::array<std::uint8_t, 4> kLeans{128, 78, 128, 178};
        std::vector<std::array<std::uint8_t, 4>> texels(static_cast<std::size_t>(kGroundTexels) * kGroundTexels, {128, 128, 255, 255});
        for (std::size_t y = 0; y < kGroundTexels; ++y) {
            for (std::size_t x = 0; x < kGroundTexels; ++x) {
                texels.push_back({kLeans.at(x % 4), kLeans.at((4 - y % 4) % 4), 240, 255});
            }
        }

        return makeGroundLayers(texels, graphics::Texture::ColorSpace::Linear);
    }

    [[nodiscard]] graphics::Texture makeGroundLayers(std::span<const std::array<std::uint8_t, 4>> texels, graphics::Texture::ColorSpace colorSpace) {
        const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(texels)};
        graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .anisotropy = 1, .colorSpace = colorSpace};
        options.setWrap(graphics::Texture::Wrap::Repeat);
        return fixture->engine().getGraphics().createTexture({.type = Device::TextureType::Array, .width = kGroundTexels, .height = kGroundTexels, .layers = 2, .levels = levels}, options);
    }

    // Four frames of 8 texels on a side in two rows, a square, a ring, a cross and a dot in white on clear white.
    [[nodiscard]] graphics::Texture makeFrameSheet() {
        // clang-format off
        constexpr std::array<std::string_view, 16> kRows{
            "................",
            ".######...####..",
            ".######..#....#.",
            ".######..#....#.",
            ".######..#....#.",
            ".######..#....#.",
            ".######...####..",
            "................",
            "................",
            "...##...........",
            "...##...........",
            ".######....##...",
            ".######....##...",
            "...##...........",
            "...##...........",
            "................",
        };
        // clang-format on
        graphics::Image sheet(16, 16, math::Color{1.0F, 1.0F, 1.0F, 0.0F});
        for (std::size_t y = 0; y < kRows.size(); ++y) {
            for (std::size_t x = 0; x < kRows.at(y).size(); ++x) {
                if (kRows.at(y).at(x) == '#') {
                    sheet.setPixel(static_cast<int>(x), static_cast<int>(y), math::Color::white());
                }
            }
        }

        return fixture->engine().getGraphics().createTexture(sheet, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    }
};

// The grid of 7 by 7 spheres of the glTF file, with metalness growing up the rows and roughness along the columns, under a sun from the upper left and the front and a dim sky, through the curve of AgX.
TEST_P(GpuRenderer3DReferenceTest, DrawsTheGridOfMaterialsOfAGltfFile) {
    useSize(kLargeSize);
    const std::shared_ptr<nodes::World> nodes = makeNodes();
    addModel(*nodes, "material-grid.glb", core::EmbeddedFiles::getMaterialGridModel());
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.5F, -0.5F, -1.0F}.getNormalized()}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 0.4F}));
    camera.position = {3.75F, 3.75F, 9.5F};
    camera.post.toneMapping = "agx";

    // Every lit pixel takes its light through the math functions of the GPU, whose last bits differ between devices, and the highlights of the smooth metals, a few pixels wide, may move by a pixel.
    expectScene("material-grid", {.channel = 4, .allowedPixels = kLargeSize * kLargeSize / 50});
}

// The cube of the glTF file with its grid of colors, its metal and roughness in bands and its normal map of domes, turned to show three faces under a sun from the upper left and a dim sky.
TEST_P(GpuRenderer3DReferenceTest, DrawsTheTexturesOfTheMaterialOfAGltfFile) {
    useSize(kLargeSize);
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), 0.6F) * math::Quat::fromAxisAngle(math::Vec3::right(), 0.45F);
    const std::shared_ptr<nodes::World> nodes = makeNodes();
    addModel(*nodes, "textured-materials.glb", core::EmbeddedFiles::getTexturedMaterialsModel(), {.rotation = turn, .scale = {2.0F, 2.0F, 2.0F}});
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.6F, -0.5F, -1.0F}.getNormalized()}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 0.3F}));
    camera.post.toneMapping = "agx";

    // Each GPU picks the mip levels of the faces that lean away and blends their texels with its own precision, and the domes of the normal map turn small differences of the normals into differences of light.
    expectScene("textured-materials", {.channel = 6, .allowedPixels = kLargeSize * kLargeSize / 50});
}

// The files of the core of glTF on one page, seen through the orthographic camera of one of them and in its point, spot and sun lights, each file in a square of 2 meters: the modes of primitives, the accessors, whose three colored squares match besides the corner that sparse values pull in, the samplers under the alpha modes and interleaved vertices, then a textured cube, a cylinder, a sphere without indices and a box mirrored and stretched under a scaled parent, then a square between two morph targets, a character bent by its joints, the same one swollen by a morph target, and boxes that share a mesh in a hierarchy, one of them mirrored.
TEST_P(GpuRenderer3DReferenceTest, DrawsEveryFileOfTheCoreOfGltfThroughItsModel) {
    // The point of the model that lies in the middle of its square, the meters from there to its edge that fill the square, and whether it turns to show its depth.
    struct File {
        std::string_view name;
        std::span<const std::uint8_t> bytes;
        math::Vec3 middle;
        float reach;
        bool isTurned;
    };
    const std::array<File, 12> kFiles{{
        {"primitive-modes.gltf", core::EmbeddedFiles::getPrimitiveModesModel(), {2.4F, -2.4F, 0.0F}, 3.4F, false},
        {"accessor-types.gltf", core::EmbeddedFiles::getAccessorTypesModel(), {1.1F, 1.1F, 0.0F}, 1.1F, false},
        {"samplers.gltf", core::EmbeddedFiles::getSamplersModel(), {1.6F, 1.6F, 0.0F}, 1.6F, false},
        {"interleaved.glb", core::EmbeddedFiles::getInterleavedModel(), {0.5F, 0.5F, 0.0F}, 0.5F, false},
        {"cube.glb", core::EmbeddedFiles::getCubeModel(), {}, 0.87F, true},
        {"cylinder.glb", core::EmbeddedFiles::getCylinderModel(), {}, 0.71F, true},
        {"icosphere.glb", core::EmbeddedFiles::getIcosphereModel(), {}, 0.5F, true},
        {"scaled-nodes.glb", core::EmbeddedFiles::getScaledNodesModel(), {1.5F, 0.0F, 0.0F}, 3.0F, true},
        {"morph.glb", core::EmbeddedFiles::getMorphModel(), {0.55F, 0.5F, 0.2F}, 0.8F, true},
        {"character.glb", core::EmbeddedFiles::getCharacterModel(), {-0.4F, 1.4F, 0.0F}, 1.6F, true},
        {"character-morph.glb", core::EmbeddedFiles::getMorphedCharacterModel(), {-0.4F, 1.4F, 0.0F}, 1.6F, true},
        {"hierarchy.glb", core::EmbeddedFiles::getHierarchyModel(), {0.5F, 1.0F, 2.5F}, 2.9F, true},
    }};
    constexpr int kColumns = 4;
    constexpr int kSquarePixels = 64;
    // The models stand behind the lights of the file, which lie in the plane of its nodes, and reach nine tenths of the way to the edges of their squares.
    constexpr float kDepth = -3.0F;
    constexpr float kFill = 0.9F;

    const std::shared_ptr<nodes::World> nodes = makeNodes();
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), 0.6F) * math::Quat::fromAxisAngle(math::Vec3::right(), 0.45F);
    for (std::size_t index = 0; index < kFiles.size(); ++index) {
        const File& file = kFiles.at(index);
        const math::Quat rotation = file.isTurned ? turn : math::Quat::identity();
        const float scale = kFill / file.reach;
        const math::Vec3 square{static_cast<float>(index % kColumns) * 2.0F - 3.0F, 2.0F - static_cast<float>(index / kColumns) * 2.0F, kDepth};
        addModel(*nodes, file.name, file.bytes, {.position = square - rotation.rotate(file.middle * scale), .rotation = rotation, .scale = {scale, scale, scale}});
    }

    // The camera keeps the format, the samples and the clear color of the fixture and takes its place and its projection from the file.
    const nodes3d::Node3D studio = addModel(*nodes, "camera-light.gltf", core::EmbeddedFiles::getCameraLightModel());
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 0.4F}));
    const graphics3d::Graphics3DPlugin& graphics = fixture->engine().getService<graphics3d::Graphics3DPlugin>();
    const graphics3d::Camera3D plan = graphics.getCamera(studio.getChildren().at(2).findComponent(graphics.getCameraType()));
    camera.projection = plan.projection;
    camera.orthographicSize = plan.orthographicSize;
    camera.nearPlane = plan.nearPlane;
    camera.farPlane = plan.farPlane;
    camera.position = plan.position;
    camera.rotation = plan.rotation;
    camera.post.toneMapping = "agx";
    constexpr int kWidth = kColumns * kSquarePixels;
    constexpr int kHeight = static_cast<int>(kFiles.size()) / kColumns * kSquarePixels;
    target = fixture->engine().getGraphics().createRenderTarget(kWidth, kHeight);

    // The light, the filters of the textures and the soft edges of the lines and points differ in their last bits between GPUs, and an edge may cover a pixel more or less. The pixels that may pass are fewer than those of the smallest square of the page, so a sampler or a color read wrong always fails.
    expectScene("gltf-core", {.channel = 6, .allowedPixels = kWidth * kHeight / 400});
}

// A gray wall lit by a warm point light on the upper left and a cool spot light on the right, whose cone ends in a soft edge.
TEST_P(GpuRenderer3DReferenceTest, LightsAWallWithAPointLightAndASpotLight) {
    addLit(makeQuad(20.0F), math::Mat4::identity());
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .color = math::Color::fromHex(0xFFC890FFU), .intensity = 3.0F, .position = {-1.2F, 0.8F, 1.0F}, .range = 100.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .color = math::Color::fromHex(0x90B8FFFFU), .intensity = 24.0F, .position = {1.2F, -0.4F, 2.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 100.0F, .innerConeAngle = 0.15F, .outerConeAngle = 0.35F}));

    // The light falls off smoothly, so only the last bits of the math of each GPU and the rounding of the soft edge of the cone differ.
    expectScene("point-and-spot-lights", {.channel = 3, .allowedPixels = kSize * kSize / 100});
}

// A floor seen from above and the side under a cube that floats over it, with the shadow of a sun straight above through four cascades, and then with the shadow of a spot light above it.
TEST_P(GpuRenderer3DReferenceTest, CastsTheShadowsOfTheSunAndOfASpotLight) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    addLit(makeFloor(), math::Mat4::identity());
    addLit(makeCube(1.0F), placedAt({0.0F, 1.5F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), 0.5F)));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});

    // The filter of a shadow compares depths whose precision differs between graphics APIs, so the pixels of the soft edge of a shadow may land a few levels apart.
    const test::ImageComparison::Tolerance tolerance{.channel = 4, .allowedPixels = kSize * kSize / 25};
    const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.2F, -1.0F, -0.1F}.getNormalized(), .castsShadows = true, .shadowCascades = 4});
    expectScene("sun-shadow", tolerance);
    world->removeLight(sun);

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .intensity = 32.0F * math::Math::kPi, .position = {0.5F, 4.0F, 0.3F}, .direction = {0.0F, -1.0F, 0.0F}, .range = 100.0F, .outerConeAngle = 1.2F, .castsShadows = true}));
    expectScene("spot-shadow", tolerance);
}

// A small square that glows at 50 times white on black spreads its glow with the bloom of the camera, through the curve of AgX.
TEST_P(GpuRenderer3DReferenceTest, SpreadsTheGlowOfAnEmissiveSurfaceWithBloom) {
    addGlow(makeQuad(0.4F), {}, 0xFFFFFFFFU, 50.0F);
    camera.post.effects = {{"bloom"}};
    camera.post.toneMapping = "agx";

    // The bloom shrinks and grows the light through a chain of images of half floats that each GPU filters and rounds with its own precision.
    expectScene("bloom", {.channel = 4, .allowedPixels = kSize * kSize / 50});
}

// Squares that glow white from middle gray to 16 times white, and red, green, blue and yellow at 4 times white, through the curves of AgX and of ACES.
TEST_P(GpuRenderer3DReferenceTest, TakesGlowsThroughTheCurvesOfAgxAndAces) {
    constexpr std::array<std::uint32_t, 8> kColors{0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU, 0xFF0000FFU, 0x00FF00FFU, 0x0000FFFFU, 0xFFFF00FFU};
    constexpr std::array<float, 8> kStrengths{0.18F, 1.0F, 4.0F, 16.0F, 4.0F, 4.0F, 4.0F, 4.0F};
    const graphics3d::Mesh3D square = makeQuad(0.9F);
    for (std::size_t index = 0; index < kColors.size(); ++index) {
        const float x = static_cast<float>(index % 4) - 1.5F;
        const float y = index < 4 ? 0.6F : -0.6F;
        addGlow(square, {x, y, 0.0F}, kColors[index], kStrengths[index]);
    }

    // Flat light goes through the exponentials and the matrices of the curve, whose last bits differ between GPUs.
    const test::ImageComparison::Tolerance tolerance{.channel = 3, .allowedPixels = kSize * kSize / 100};
    camera.post.toneMapping = "agx";
    expectScene("tone-mapping-agx", tolerance);
    camera.post.toneMapping = "aces";
    expectScene("tone-mapping-aces", tolerance);
}

// The light of a gray wall under a sun at an angle and a point light, which a view writes in linear light without a curve into a target of half floats, read back as floats.
TEST_P(GpuRenderer3DReferenceTest, WritesTheLinearLightOfAViewIntoATargetOfHalfFloats) {
    useLight();
    addLit(makeQuad(20.0F), math::Mat4::identity());
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.0F, -0.5F, -1.0F}.getNormalized()}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 0.6F, .position = {0.8F, 0.6F, 0.7F}, .range = 100.0F}));

    // Half floats keep about a thousandth of each value, and the math of each GPU adds its last bits, so a pixel may differ by a hundredth of its light, a little more where the falloff of the lamp is steepest.
    test::ImageComparison::expectLightReference(readLight(3), "3d/linear-light", {.relative = 0.01F, .allowedPixels = kSize * kSize / 100});
}

// A white surface cut by the alpha of a texture that fades across it, turned so its cut runs at a slant. A texel of its 256 spans about a pixel, so the weights of the filter, which a GPU rounds to as few as 16 steps between two texels, move the cut by far less than a pixel.
TEST_P(GpuRenderer3DReferenceTest, CutsAMaskedSurfaceAtItsAlpha) {
    constexpr int kSteps = 256;
    constexpr float kMiddle = 127.5F;

    // The alpha falls by five 255ths in each texel, so a GPU that filters in 8 bits and rounds down moves the cut by a fifth of a texel at most.
    constexpr float kSlope = 5.0F;
    graphics::Image ramp(kSteps, 1, math::Color::white());
    for (int x = 0; x < kSteps; ++x) {
        const float alpha = 0.5F + kSlope * (kMiddle - static_cast<float>(x)) / 255.0F;
        ramp.setPixel(x, 0, {1.0F, 1.0F, 1.0F, std::clamp(alpha, 0.0F, 1.0F)});
    }
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(ramp, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const graphics3d::Material3D cut = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = texture, .alphaMode = graphics3d::Material3D::AlphaMode::Mask, .alphaCutoff = 0.5F});
    static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {cut}, .transform = placedAt({}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.4F))}));

    // The surface keeps its flat color, and only the pixels whose centers lie where the filtered alpha meets the cutoff may fall on the other side of the cut.
    expectScene("alpha-mask", {.channel = 1, .allowedPixels = kSize / 4});
}

// A white leaf that covers a third of each pixel by its hashed alpha, which temporal antialiasing averages over the frames into a third of its light.
TEST_P(GpuRenderer3DReferenceTest, AveragesTheHashedAlphaOfALeafOverTheFrames) {
    const graphics3d::Material3D leaf = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromLinear({1.0F, 1.0F, 1.0F, 1.0F / 3.0F}), .alphaMode = graphics3d::Material3D::AlphaMode::Hashed});
    static_cast<void>(world->add({.mesh = makeQuad(3.0F), .materials = {leaf}}));
    camera.antialiasing = "temporal";

    // The hash runs on the float math of each GPU, so the noise that the frames leave in the average differs in a few levels from device to device, more where the history clamps it at the edges of the leaf.
    expectScene("alpha-hash", {.channel = 12, .allowedPixels = kSize * kSize / 10}, kSettleFrames * 2);
}

// A red and a blue pane that cross through one point in front of an opaque gray wall, which weighted transparency mixes by their alpha and their distance without an order.
TEST_P(GpuRenderer3DReferenceTest, MixesCrossingPanesWithWeightedTransparency) {
    const graphics3d::Mesh3D pane = makeQuad(3.0F);
    addUnlit(makeQuad(20.0F), placedAt({0.0F, 0.0F, -3.0F}), kGray);
    addUnlit(pane, placedAt({}, math::Quat::fromAxisAngle(math::Vec3::up(), 0.5F)), {1.0F, 0.0F, 0.0F, 0.5F}, graphics3d::Material3D::AlphaMode::Blend);
    addUnlit(pane, placedAt({}, math::Quat::fromAxisAngle(math::Vec3::up(), -0.5F)), {0.0F, 0.0F, 1.0F, 0.5F}, graphics3d::Material3D::AlphaMode::Blend);
    camera.transparency = graphics3d::Camera3D::Transparency::Weighted;

    // The weights take powers of the distance of each pixel in half floats, whose last bits differ between GPUs.
    expectScene("weighted-transparency", {.channel = 3, .allowedPixels = kSize * kSize / 100});
}

// A white triangle on black under temporal antialiasing, in the first frame of a fresh view, in its second and once its history settled, each from a fresh engine, so every device draws the same jitter in each frame.
TEST_P(GpuRenderer3DReferenceTest, SmoothsTheEdgesOfATriangleWithTemporalAntialiasingFrameByFrame) {
    camera.antialiasing = "temporal";
    for (const int frame : kSequenceFrames) {
        if (frame != kSequenceFrames.front()) {
            restartEngine();
        }

        addSlopedTriangle();

        // The jitter of each frame follows the count of the frames of the view, so every device samples the same points, and only the blend of the history rounds in half floats.
        expectScene(std::format("temporal-antialiasing-frame-{}", frame), {.channel = 3, .allowedPixels = kSize * kSize / 100}, frame);
    }
}

// A glowing box mirrored in a polished floor by the reflections of the screen, in the first frame of a fresh view, in its second and once its denoiser settled, each from a fresh engine, so every device draws the same noise in each frame.
TEST_P(GpuRenderer3DReferenceTest, MirrorsABoxInAFloorWithTheReflectionsOfTheScreenFrameByFrame) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const graphics3d::ViewEffect3D::Support support = graphics3d::ScreenReflections3D(graphics).getSupport(renderer.getTier(), graphics.getGpu().getCapabilities());
    if (support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << "The device keeps no light of the frame before, which the reflections of the screen read.";
    }

    camera.effects = {"screenReflections"};
    for (const int frame : kSequenceFrames) {
        if (frame != kSequenceFrames.front()) {
            restartEngine();
        }

        addMirrorScene();

        // The rays step through the depth in floats whose last bits differ between GPUs, so a ray may stop a step apart where the reflection meets the edges of the box, and the denoiser rounds its blend in half floats.
        expectScene(std::format("screen-reflections-frame-{}", frame), {.channel = 6, .allowedPixels = kLargeSize * kLargeSize / 50}, frame);
    }
}

// The edge of a white wall that leans a little off the vertical, and a white square turned by a third of a right angle, whose stairs subpixel morphological antialiasing turns into ramps.
TEST_P(GpuRenderer3DReferenceTest, SmoothsLeaningEdgesWithSmaa) {
    camera.antialiasing = "smaa";
    camera.position = {};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    const float lean = 0.08F;
    addUnlit(makeQuad(20.0F), placedAt({-10.0F * std::cos(lean) - 0.6F, -10.0F * std::sin(lean), -2.0F}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, lean)), math::Color::white());
    addUnlit(makeQuad(0.6F), placedAt({0.5F, 0.3F, -2.0F}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kPi / 6.0F)), math::Color::white());

    // The edges, their weights and the blend read their textures at the centers of texels, so only the last bits of the blend of the light differ between GPUs.
    expectScene("smaa", {.channel = 2, .allowedPixels = kSize * kSize / 100});
}

// Flat colors without light, whose channels are 0 or 1, on rectangles whose corners lie on whole pixels of an orthographic view, and a white strip cut into squares by the alpha of a texture of 6 by 2 texels without filtering, each texel 8 pixels on a side, so every pixel center lies inside one rectangle and one texel and every device draws every pixel alike.
TEST_P(GpuRenderer3DReferenceTest, DrawsFlatColorsAndAMaskedCutExactly) {
    lookFlat();
    addUnlit(makeRectangle(-3.0F, 1.0F, 2.0F, 2.0F), math::Mat4::identity(), {1.0F, 0.0F, 0.0F, 1.0F});
    addUnlit(makeRectangle(-1.0F, 1.0F, 2.0F, 2.0F), math::Mat4::identity(), {0.0F, 1.0F, 0.0F, 1.0F});
    addUnlit(makeRectangle(1.0F, 1.0F, 2.0F, 2.0F), math::Mat4::identity(), {0.0F, 0.0F, 1.0F, 1.0F});
    addUnlit(makeRectangle(-2.0F, -1.0F, 4.0F, 1.0F), math::Mat4::identity(), {1.0F, 1.0F, 0.0F, 1.0F});

    graphics::Image checker(6, 2, math::Color::white());
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 6; ++x) {
            if ((x + y) % 2 == 1) {
                checker.setPixel(x, y, {1.0F, 1.0F, 1.0F, 0.0F});
            }
        }
    }

    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(checker, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const graphics3d::Material3D cut = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = texture, .alphaMode = graphics3d::Material3D::AlphaMode::Mask, .alphaCutoff = 0.5F});
    static_cast<void>(world->add({.mesh = makeRectangle(-3.0F, -4.0F, 6.0F, 2.0F), .materials = {cut}}));

    expectScene("unlit-exact", test::ImageComparison::kExact);
}

// Three white squares with layers and stencils of their own on a magenta background, and a square in front of the lower half of the second, under an effect that takes the red away: it changes exactly the pixels whose nearest surface holds the layer and the stencil of its mask, up to the highest stencil, or with the inverted mask exactly the others and the background.
TEST_P(GpuRenderer3DReferenceTest, TakesTheStencilsAndLayersOfAMaskExactly) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    if (!fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(renderer.getDepthFormat()).sample) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which masks read.";
    }

    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getPostScanlinesShader());
    const auto cyan = std::make_shared<graphics3d::PostMaterial3D>(fixture->engine().getGraphics(), graphics3d::PostMaterial3D::Options{.shader = shader, .stage = graphics3d::PostEffect3D::Stage::Output});
    const math::Color unmasked = math::Color::white();
    const math::Color masked{0.0F, 1.0F, 1.0F, 1.0F};
    const math::Color background{1.0F, 0.0F, 1.0F, 1.0F};
    cyan->set("tint", masked);
    const core::Connection connection = renderer.addPostEffect("cyan", cyan);

    lookFlat();
    camera.clearColor = background;
    const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = unmasked});
    static_cast<void>(world->add({.mesh = makeRectangle(-3.0F, -1.0F, 2.0F, 2.0F), .materials = {material}, .layers = 1, .stencil = 0}));
    static_cast<void>(world->add({.mesh = makeRectangle(-1.0F, -1.0F, 2.0F, 2.0F), .materials = {material}, .layers = 2, .stencil = 7}));
    static_cast<void>(world->add({.mesh = makeRectangle(1.0F, -1.0F, 2.0F, 2.0F), .materials = {material}, .layers = 6, .stencil = 255}));
    static_cast<void>(world->add({.mesh = makeRectangle(-1.0F, -1.0F, 2.0F, 1.0F), .materials = {material}, .transform = placedAt({0.0F, 0.0F, 1.0F}), .layers = 1, .stencil = 0}));

    graphics::Image plain(kSize, kSize, background);
    paint(plain, -3, -1, 6, 2, unmasked);

    camera.post.effects = {{.name = "cyan", .mask = graphics3d::Camera3D::PostMask{.stencil = 7}}};
    graphics::Image middle = plain;
    paint(middle, -1, 0, 2, 1, masked);
    expectPixels(middle, "The mask of the stencil 7");

    camera.post.effects = {{.name = "cyan", .mask = graphics3d::Camera3D::PostMask{.stencil = 255}}};
    graphics::Image right = plain;
    paint(right, 1, -1, 2, 2, masked);
    expectPixels(right, "The mask of the stencil 255");

    camera.post.effects = {{.name = "cyan", .mask = graphics3d::Camera3D::PostMask{.layers = 2}}};
    graphics::Image layered = right;
    paint(layered, -1, 0, 2, 1, masked);
    expectPixels(layered, "The mask of the second layer");

    camera.post.effects = {{.name = "cyan", .mask = graphics3d::Camera3D::PostMask{.layers = 2, .stencil = 7, .invert = true}}};
    graphics::Image inverted(kSize, kSize, math::Color{0.0F, 0.0F, 1.0F, 1.0F});
    paint(inverted, -3, -1, 6, 2, masked);
    paint(inverted, -1, 0, 2, 1, unmasked);
    expectPixels(inverted, "The inverted mask of the second layer and the stencil 7");
}

// Red squares a centimeter in front of green ones, one pair added from the front and one from the back, and a green plane that turns by an eighth of a turn through a red one along the middle of the view: the depth keeps the nearest surface in every pixel, with and without a pass of depth first.
TEST_P(GpuRenderer3DReferenceTest, KeepsTheNearestSurfaceOfEveryPixelExactly) {
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    lookFlat();
    addUnlit(makeRectangle(-3.0F, 1.0F, 2.0F, 2.0F), math::Mat4::identity(), red);
    addUnlit(makeRectangle(-3.0F, 1.0F, 2.0F, 2.0F), placedAt({0.0F, 0.0F, -0.01F}), green);
    addUnlit(makeRectangle(1.0F, 1.0F, 2.0F, 2.0F), placedAt({0.0F, 0.0F, -0.01F}), green);
    addUnlit(makeRectangle(1.0F, 1.0F, 2.0F, 2.0F), math::Mat4::identity(), red);

    // The turned plane covers the same 4 meters of the view, whose left half comes toward the camera.
    const float reach = 2.0F * std::numbers::sqrt2_v<float>;
    addUnlit(makeRectangle(-2.0F, -3.0F, 4.0F, 2.0F), math::Mat4::identity(), red);
    addUnlit(makeRectangle(-reach, -3.0F, 2.0F * reach, 2.0F), placedAt({}, math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 4.0F)), green);

    graphics::Image expected(kSize, kSize, math::Color::black());
    paint(expected, -3, 1, 2, 2, red);
    paint(expected, 1, 1, 2, 2, red);
    paint(expected, -2, -3, 2, 2, green);
    paint(expected, 0, -3, 2, 2, red);

    for (const bool prepass : {false, true}) {
        camera.depthPrepass = prepass;
        expectPixels(expected, prepass ? "The view with a pass of depth first" : "The view without a pass of depth first");
    }
}

// A tile map of squares that cover the lower half of their cells of 2 meters, in four of its orientations and two colors over two chunks, draws each square where its cell and its orientation place it, and an edit of the cells shows in the next image.
TEST_P(GpuRenderer3DReferenceTest, DrawsTheTilesOfAMapInTheirCellsExactly) {
    using Direction = terrain3d::TileOrientation3D::Direction;
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    lookFlat();

    const auto tileset = std::make_shared<terrain3d::Tileset3D>();
    const graphics3d::Mesh3D half = makeRectangle(-1.0F, 0.0F, 2.0F, 1.0F);
    static_cast<void>(tileset->addTile({.name = "red", .mesh = half, .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = red})}}));
    static_cast<void>(tileset->addTile({.name = "green", .mesh = half, .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = green})}}));
    const auto map = std::make_shared<terrain3d::TileMap3D>(tileset, math::Vec3{2.0F, 2.0F, 2.0F});
    map->setTile({-2, 0, 0}, {.tile = 0});
    map->setTile({-1, 0, 0}, {.tile = 0, .orientation = {Direction::Right, 0}});
    map->setTile({0, 0, 0}, {.tile = 0, .orientation = {Direction::Left, 0}});
    map->setTile({1, 0, 0}, {.tile = 1});
    map->setTile({-2, 1, 0}, {.tile = 0, .orientation = {Direction::Down, 2}});

    const std::shared_ptr<nodes::World> level = fixture->engine().getService<nodes::NodesPlugin>().createWorld();
    const terrain3d::Terrain3DPlugin& plugin = fixture->engine().getService<terrain3d::Terrain3DPlugin>();
    world = fixture->engine().getService<graphics3d::Graphics3DPlugin>().getRenderWorld(*level);
    const nodes::Component component = level->getTree<nodes3d::NodeTree3D>()->add({.position = {0.0F, -2.0F, -1.0F}}).addComponent(plugin.getTileMapType());
    plugin.setTileMap(component, map);

    graphics::Image expected(kSize, kSize, math::Color::black());
    paint(expected, -4, -2, 2, 1, red);
    paint(expected, -2, -2, 1, 2, red);
    paint(expected, 1, -2, 1, 2, red);
    paint(expected, 2, -2, 2, 1, green);
    paint(expected, -4, 1, 2, 1, red);
    expectPixels(expected, "The tile map");

    map->setTile({0, 0, 0}, {});
    map->setTile({1, 1, 0}, {.tile = 1});
    paint(expected, 1, -2, 1, 2, math::Color::black());
    paint(expected, 2, 0, 2, 1, green);
    expectPixels(expected, "The tile map after an edit");
}

// A round hill of grass on the left and of stones on the right under a sun from the upper left and a dim sky. The two paint layers meet along the middle by their heights, so the stones stand out of the grass before the grass gives way, and the steep side of the hill takes both layers along the axes of the world instead of stretching them.
TEST_P(GpuRenderer3DReferenceTest, PaintsAHillWithTwoLayersThatMeetByTheirHeights) {
    useSize(kLargeSize);
    constexpr int kResolution = 33;
    constexpr float kSide = 8.0F;
    const auto terrain = std::make_shared<terrain3d::Terrain3D>(terrain3d::Terrain3D::Options{.resolution = kResolution, .size = kSide, .position = {-kSide * 0.5F, 0.0F, -kSide * 0.5F}, .chunkCells = kResolution - 1, .layers = 2});
    std::vector<float> heights;
    std::vector<std::uint8_t> weights;
    for (int row = 0; row < kResolution; ++row) {
        for (int column = 0; column < kResolution; ++column) {
            const float x = static_cast<float>(column) * terrain->getSpacing() - kSide * 0.5F;
            const float z = static_cast<float>(row) * terrain->getSpacing() - kSide * 0.5F;
            const float share = std::clamp((3.25F - std::sqrt(x * x + z * z)) / 2.5F, 0.0F, 1.0F);
            heights.push_back(3.0F * share * share * (3.0F - 2.0F * share));

            const auto stone = static_cast<std::uint8_t>(std::clamp(column * 16 - 128, 0, 255));
            weights.push_back(static_cast<std::uint8_t>(255 - stone));
            weights.push_back(stone);
        }
    }

    terrain->setHeights(heights);
    terrain->setWeights(weights);

    graphics::Device& device = fixture->engine().getGraphics();
    graphics3d::Material3D::Options options;
    options.shader = fixture->engine().getService<graphics3d::Graphics3DPlugin>().getShaders().getSurface("terrain");
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    material.setTexture("terrain_colors", makeGroundColors());
    material.setTexture("terrain_normals", makeGroundNormals());
    terrain3d::TerrainSurface3D ground({.layers = {{.tile = 2.0F, .roughness = 1.0F}, {.tile = 2.0F, .roughness = 0.6F}}, .blendDepth = 0.4F});
    ground.update(device, terrain, material);

    const std::array tiles{terrain3d::TerrainLod3D::Tile{.terrain = terrain.get()}};
    terrain3d::TerrainLod3D lod;
    for (const terrain3d::TerrainLod3D::Chunk& chunk : lod.select(tiles, camera.position, {})) {
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(device, terrain3d::TerrainLod3D::buildMesh(tiles, chunk)), .materials = {material}, .transform = placedAt(terrain3d::TerrainLod3D::getOrigin(*terrain, chunk))}));
    }

    addDaylight();
    camera.position = {0.0F, 4.5F, 6.0F};
    camera.lookAt({0.0F, 0.8F, 0.0F});

    // Each GPU filters the texels of the layers with its own precision, which moves the narrow edges where one layer rises over the other.
    expectScene("terrain-layers", {.channel = 3, .allowedPixels = kLargeSize * kLargeSize / 100});
}

// Smooth hills of one plain layer under a sun from the upper left and a dim sky, whose chunks take three levels of detail from the front to the back. The light passes over the edges where the levels meet as if one mesh drew the ground, and no gap opens between them.
TEST_P(GpuRenderer3DReferenceTest, LightsHillsAcrossTheEdgesOfTheirLevels) {
    useSize(kLargeSize);
    constexpr int kResolution = 129;
    const auto hills = std::make_shared<terrain3d::Terrain3D>(terrain3d::Terrain3D::Options{.resolution = kResolution, .size = 16.0F, .height = 4.0F, .chunkCells = 8});
    std::vector<float> heights;
    for (int row = 0; row < kResolution; ++row) {
        for (int column = 0; column < kResolution; ++column) {
            const float x = static_cast<float>(column) * hills->getSpacing();
            const float z = static_cast<float>(row) * hills->getSpacing();
            heights.push_back(1.2F + std::sin(x * 1.1F) * std::cos(z * 0.8F) * 0.9F);
        }
    }

    hills->setHeights(heights);
    const std::shared_ptr<nodes::World> nodes = makeNodes();
    terrain3d::Terrain3DPlugin& terrains = fixture->engine().getService<terrain3d::Terrain3DPlugin>();
    nodes::Component ground = nodes->getTree<nodes3d::NodeTree3D>()->add({}).addComponent(terrains.getTerrainType());
    graphics3d::Material3D::Options options;
    options.shader = fixture->engine().getService<graphics3d::Graphics3DPlugin>().getShaders().getSurface("terrain");
    graphics3d::Material3D material = graphics3d::Material3D::create(options);

    // Every texel of the layer is the same, so only the light tells the shape of the ground.
    constexpr std::size_t kLayerTexels = static_cast<std::size_t>(kGroundTexels) * kGroundTexels * 2;
    const std::vector<std::array<std::uint8_t, 4>> clay(kLayerTexels, {188, 178, 164, 255});
    const std::vector<std::array<std::uint8_t, 4>> flat(kLayerTexels, {128, 128, 255, 255});
    material.setTexture("terrain_colors", makeGroundLayers(clay, graphics::Texture::ColorSpace::Srgb));
    material.setTexture("terrain_normals", makeGroundLayers(flat, graphics::Texture::ColorSpace::Linear));
    terrains.setMaterial(ground, material);
    terrains.setTerrain(ground, hills);
    addDaylight();
    camera.position = {2.0F, 4.0F, 17.0F};
    camera.lookAt({7.0F, 0.6F, 9.0F});

    // The chunks build on the workers and show together, in the frame after the last one is ready.
    // clang-format off
    ASSERT_TRUE(fixture->frameUntil([this] {
        drawFrames(1);
        return world->size() > 0;
    })) << "The chunks of the terrain never showed.";
    // clang-format on

    // The ridges stand before the ones behind them, where a rounded vertex moves the outline by a pixel.
    expectScene("terrain-levels", {.channel = 3, .allowedPixels = kLargeSize * kLargeSize / 100});
}

// Four particles that rise from one emitter toward the camera, an eighth, three, five and seven eighths of a second into a life of a second, so each shows another frame of the sheet, larger and further along the colors than the one behind it.
TEST_P(GpuRenderer3DReferenceTest, PlaysTheFramesAndTheColorsOfParticlesOverTheirLives) {
    const math::Color orange{1.0F, 0.6F, 0.1F, 1.0F};
    const math::Color ember{0.8F, 0.0F, 0.2F, 0.25F};
    const std::shared_ptr<particles3d::ParticleEmitter3D> emitter = fixture->engine().getService<particles3d::Particles3DPlugin>().makeEmitter({.texture = makeFrameSheet(), .frameGrid = {.columns = 2, .rows = 2}, .rate = 4.0F, .speed = {3.0F, 3.0F}, .direction = {0.0F, 1.0F, 0.3F}, .spread = 0.0F, .startSize = {0.7F, 0.7F}, .endSize = {1.3F, 1.3F}, .colors = {math::Color::white(), orange, ember}});
    emitter->setPosition({0.0F, -1.7F, 0.0F});
    for (int step = 0; step < 17; ++step) {
        emitter->update(0.125F);
    }

    world->addPart(emitter);

    // Each GPU filters the edges of the shapes with its own precision, and the quads that overlap blend in half floats.
    expectScene("particles", {.channel = 3, .allowedPixels = kSize * kSize / 100});
}

// A white bar that turns by a quarter of a radian in every frame smears along its way, more toward its ends, beside a square that holds still and stays sharp.
TEST_P(GpuRenderer3DReferenceTest, SmearsATurningBarWithMotionBlur) {
    if (!fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(graphics3d::ViewEffect3D::kMotionFormat).render) {
        GTEST_SKIP() << "The device draws no half floats, which the motion image of the G-buffer holds.";
    }

    useSize(kLargeSize);
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    const graphics3d::MeshInstance3D bar = world->add({.mesh = makeRectangle(-1.2F, -0.2F, 2.4F, 0.4F), .materials = {white}});
    addUnlit(makeQuad(0.6F), placedAt({1.6F, -1.6F, 0.0F}), {0.2F, 0.6F, 1.0F, 1.0F});
    camera.post.effects = {{.name = "motionBlur", .settings = graphics3d::PostSettings3D::of(graphics3d::MotionBlur3D::Options{.intensity = 1.0F, .maxLength = 0.25F})}};

    // The frames before the turn compile every program of the view, so the engine completes each frame of the turn and the last one always shows the bar at the same angle.
    drawFrames(3);
    constexpr int kTurns = 3;
    // clang-format off
    const auto turn = std::make_shared<test::DrawingScene>([this, bar, left = kTurns](core::Engine& engine) mutable {
        --left;
        world->setTransform(bar, placedAt({-0.4F, 0.4F, 0.0F}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.4F - 0.25F * static_cast<float>(left))));
        engine.getFrameComposer().beginCapture(target);
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
        engine.getFrameComposer().endCapture();
    }, kTurns);
    // clang-format on
    fixture->engine().getService<core::SceneManager>().replace(turn);
    ASSERT_TRUE(fixture->frameUntil([this, &turn] { return turn->hasDrawnItsFrames(fixture->engine()); })) << "The bar never turned.";

    // The motion of each pixel comes from half floats and the samples along it lie between texels, so only their last bits differ between GPUs.
    test::ImageComparison::expectReference(readTarget(target), "3d/motion-blur", {.channel = 3, .allowedPixels = kLargeSize * kLargeSize / 100});
}

// Small bright squares in front of a gray card and behind it, which stands in the focus of a lens of six blades: the squares open into hexagons, the ones in front spread over the edge of the card, the one behind stops at it, and the card stays sharp.
TEST_P(GpuRenderer3DReferenceTest, OpensBrightSquaresIntoTheBladesOfTheDepthOfField) {
    const gpu::Device::FormatSupport& halves = fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::Rgba16Float);
    if (!halves.render || !halves.filter) {
        GTEST_SKIP() << "The device draws or filters no images of half floats, which hold the light and the blur of a depth of field.";
    }

    constexpr int kSide = 256;
    useSize(kSide);
    addUnlit(makeQuad(1.4F), math::Mat4::identity(), kGray);
    const graphics3d::Mesh3D near = makeQuad(0.04F);
    addGlow(near, {-0.95F, 0.6F, 1.5F}, 0xFFB060FFU, 40.0F);
    addGlow(near, {-0.45F, -0.4F, 1.5F}, 0xFFB060FFU, 40.0F);
    const graphics3d::Mesh3D far = makeQuad(0.12F);
    addGlow(far, {1.5F, 0.7F, -4.0F}, 0x70A0FFFFU, 40.0F);
    addGlow(far, {3.0F, -2.0F, -4.0F}, 0x70A0FFFFU, 40.0F);
    camera.post.effects = {{.name = "depthOfField", .settings = graphics3d::PostSettings3D::of(graphics3d::DepthOfField3D::Options{.focusDistance = 4.0F, .focusRange = 0.5F, .nearTransition = 1.0F, .farTransition = 2.0F, .maxBlur = 0.05F, .blades = 6})}};

    // The blur gathers half floats at points between the texels, which each GPU filters with its own precision.
    expectScene("depth-of-field", {.channel = 3, .allowedPixels = kSide * kSide / 100});
}

// A warm lamp off the middle of the view over a dark blue wall adds its glow and the ghosts of the lens, which lie on the line from the lamp through the middle, each in a color and a size of its own.
TEST_P(GpuRenderer3DReferenceTest, ScattersALampInTheLensAlongTheLineThroughTheMiddle) {
    useSize(kLargeSize);
    addUnlit(makeQuad(20.0F), placedAt({0.0F, 0.0F, -2.0F}), {0.05F, 0.08F, 0.2F, 1.0F});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .color = math::Color::fromHex(0xFFD8A0FFU), .intensity = 14.0F, .position = {0.9F, 0.6F, 0.0F}, .lensFlare = true}));
    camera.post.effects = {{"lensFlares"}};

    // The discs fade smoothly over the wall in half floats, so only the last bits of their light differ between GPUs.
    expectScene("lens-flares", {.channel = 3, .allowedPixels = kLargeSize * kLargeSize / 100});
}

// A warm lamp between two dark blue plates of one size on the view: the left one, in front of the lamp, cuts the glow and throws a shadow that widens away from the lamp, while the glow passes over the right one, behind the lamp, without a shadow. The shafts take the color of the lamp and run straight away from it in every direction.
TEST_P(GpuRenderer3DReferenceTest, CutsTheShaftsOfALampByThePlateInFrontOfItAlone) {
    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which the shafts of light read.";
    }

    constexpr int kWidth = 192;
    target = fixture->engine().getGraphics().createRenderTarget(kWidth, kLargeSize);
    const math::Color blue{0.1F, 0.15F, 0.3F, 1.0F};
    addUnlit(makeRectangle(-0.225F, -0.075F, 0.5F, 0.6F), placedAt({0.0F, 0.0F, 1.0F}), blue);
    addUnlit(makeRectangle(0.95F, -0.15F, 1.0F, 1.2F), placedAt({0.0F, 0.0F, -2.0F}), blue);
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .color = math::Color::fromHex(0xFFB060FFU), .intensity = 26.0F, .position = {0.5F, 0.3F, 0.0F}, .lightShafts = true}));
    camera.post.effects = {{"lightShafts"}};

    // Each pixel gathers the glow at places between the texels, which each GPU filters with its own precision.
    expectScene("light-shafts", {.channel = 3, .allowedPixels = kWidth * kLargeSize / 100});
}

// A panorama of eight columns of colors, light at its top and dark at its bottom, around a camera that looks up and to the right, so the columns lean toward each other and the light falls from the top of the view to its bottom.
TEST_P(GpuRenderer3DReferenceTest, ShowsAPanoramaAroundACameraThatLooksUp) {
    constexpr std::array<std::uint32_t, 8> kColumns{0xE04040FFU, 0xE0A040FFU, 0xD0D040FFU, 0x40C040FFU, 0x40C0C0FFU, 0x4060E0FFU, 0xA040E0FFU, 0xE0E0E0FFU};
    constexpr int kPanoramaWidth = 64;
    constexpr int kPanoramaHeight = 32;
    graphics::Image panorama(kPanoramaWidth, kPanoramaHeight);
    for (int y = 0; y < kPanoramaHeight; ++y) {
        const float light = 1.0F - 0.75F * static_cast<float>(y) / static_cast<float>(kPanoramaHeight - 1);
        for (int x = 0; x < kPanoramaWidth; ++x) {
            const math::Color color = math::Color::fromHex(kColumns.at(static_cast<std::size_t>(x) * kColumns.size() / kPanoramaWidth));
            panorama.setPixel(x, y, {color.r * light, color.g * light, color.b * light, 1.0F});
        }
    }

    useSize(kLargeSize);
    camera.position = {};
    camera.lookAt({0.6F, 0.5F, -1.0F});
    camera.clear = graphics3d::Camera3D::Clear::Image;
    camera.background.image = fixture->engine().getGraphics().createTexture(panorama, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    camera.background.projection = graphics3d::Camera3D::BackgroundProjection::Equirect360;

    // The angles of the directions differ in their last bits between GPUs, which shows only along the edges of the columns.
    expectScene("panorama", {.channel = 3, .allowedPixels = kLargeSize * kLargeSize / 100});
}

// A box in the corner of a floor and two walls under an even sky, whose creases darken by the ambient occlusion of each method, each from a fresh engine, so every device draws the same noise.
TEST_P(GpuRenderer3DReferenceTest, DarkensTheCreasesOfACornerWithEachAmbientOcclusion) {
    using Occlusion = graphics3d::AmbientOcclusion3D;
    constexpr std::array<Occlusion::Method, 2> kMethods{Occlusion::Method::Hemisphere, Occlusion::Method::Horizons};
    for (const Occlusion::Method method : kMethods) {
        if (method != kMethods.front()) {
            restartEngine();
        }

        useSize(kLargeSize);
        const std::string name{core::EnumNames<Occlusion::Method>::name(method)};
        const core::Connection occlusion = fixture->engine().getService<graphics3d::Renderer3D>().addEffect(name, std::make_shared<Occlusion>(fixture->engine().getGraphics(), Occlusion::Options{.method = method}));
        const graphics3d::Mesh3D wall = makeQuad(20.0F);
        addLit(makeFloor(), math::Mat4::identity());
        addLit(wall, placedAt({0.0F, 0.0F, -1.0F}));
        addLit(wall, placedAt({-1.0F, 0.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 2.0F)));
        addLit(makeCube(0.8F), placedAt({-0.3F, 0.4F, -0.3F}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 2.0F * math::Math::kPi}));
        camera.position = {1.8F, 1.8F, 2.2F};
        camera.lookAt({-0.2F, 0.3F, -0.2F});
        camera.effects = {name};

        // The rays step through the depth in floats whose last bits differ between GPUs, and the denoiser rounds its blend in half floats.
        expectScene(std::format("ambient-occlusion-{}", name), {.channel = 6, .allowedPixels = kLargeSize * kLargeSize / 50}, kSettleFrames);
    }
}

// A glowing red wall beside a white floor and a white box, which take its light by the global illumination of the screen alone, once the denoiser settled.
TEST_P(GpuRenderer3DReferenceTest, BouncesTheLightOfAGlowingWallWithTheGlobalIlluminationOfTheScreen) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<graphics3d::Renderer3D>();
    const graphics3d::ViewEffect3D::Support support = graphics3d::ScreenGlobalIllumination3D(graphics).getSupport(renderer.getTier(), graphics.getGpu().getCapabilities());
    if (support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << support.reason;
    }

    useSize(kLargeSize);
    const graphics3d::Material3D white = graphics3d::Material3D::create({.baseColor = math::Color::white(), .roughness = 1.0F});
    static_cast<void>(world->add({.mesh = makeFloor(), .materials = {white}}));
    static_cast<void>(world->add({.mesh = makeCube(0.7F), .materials = {white}, .transform = placedAt({0.2F, 0.35F, -0.2F})}));
    addUnlit(makeQuad(20.0F), placedAt({-1.0F, 0.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 2.0F)), {1.0F, 0.0F, 0.0F, 1.0F});
    camera.position = {1.4F, 2.2F, 2.6F};
    camera.lookAt({-0.3F, 0.1F, -0.1F});
    camera.effects = {"screenGlobalIllumination"};

    // The rays step through the depth in floats whose last bits differ between GPUs, so a ray may stop a step apart, and the denoiser rounds its blend in half floats.
    expectScene("screen-global-illumination", {.channel = 6, .allowedPixels = kLargeSize * kLargeSize / 50}, kSettleFrames);
}

// Water over a bed that rises to a shore at the back, under two waves that stand at the first second, a sun and a sky, seen from above: the bed shows through the shallow water and fades into its color where it deepens, and foam breaks on the crests. The ripples stand still, so no frame differs from the one before.
TEST_P(GpuRenderer3DReferenceTest, ShowsABedThroughWaterThatDeepensUnderTwoWaves) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    useSize(kLargeSize);
    const graphics3d::Graphics3DPlugin& plugin = fixture->engine().getService<graphics3d::Graphics3DPlugin>();
    const graphics3d::Material3D sand = graphics3d::Material3D::create({.baseColor = math::Color::fromHex(0xD8BE8CFFU), .roughness = 1.0F});
    static_cast<void>(world->add({.mesh = makeFloor(), .materials = {sand}, .transform = placedAt({0.0F, -0.9F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::right(), 0.3F))}));

    graphics3d::Material3D::Options options{.transmission = 1.0F, .doubleSided = true};
    options.shader = plugin.getShaders().getSurface("water");
    graphics3d::Material3D sea = graphics3d::Material3D::create(options);
    sea.set("water_color", std::array{0.05F, 0.3F, 0.4F, 1.0F});
    sea.set("water_foam", std::array{0.9F, 0.95F, 1.0F, 0.4F});
    sea.set("water_surface", std::array{0.1F, 0.1F, 2.0F, 0.0F});
    sea.set("water_transmission", std::array{0.9F, 1.0F, 2.0F, 0.0F});
    static_cast<void>(world->add({.mesh = makeGrid(64, 16.0F), .materials = {sea}}));
    const math::GerstnerWaves3D waves({{.direction = {0.3F, 1.0F}, .wavelength = 4.0F, .amplitude = 0.2F, .steepness = 0.8F}, {.direction = {1.0F, 0.4F}, .wavelength = 2.5F, .amplitude = 0.08F, .steepness = 0.6F}});
    world->addPart(plugin.createWater({.material = sea, .waves = waves, .time = 1.0}));

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.6F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.4F, 0.35F, 0.3F, 1.0F}, .intensity = 1.5F}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{-0.4F, -1.0F, -0.3F}.getNormalized()}));
    camera.position = {0.0F, 4.5F, 5.0F};
    camera.lookAt({0.0F, 0.0F, -0.5F});

    // The waves take sines and the bent light reads the view behind the water between its texels, so the highlights of the sun and the edges of the foam may move by a pixel from device to device.
    expectScene("water", {.channel = 6, .allowedPixels = kLargeSize * kLargeSize / 50});
}

// Rows of blades of grass seen from above that each turn another way and lean to the right along the wind, more where a gust passes, while a sphere in the middle pushes the blades around it outward. The time of the world stands still, so the gusts do too.
TEST_P(GpuRenderer3DReferenceTest, LeansTurnedBladesOfAMeadowAlongTheWindAndAwayFromASphere) {
    constexpr float kHeight = 0.6F;
    useSize(kLargeSize);
    addDaylight();
    addLit(makeFloor(), math::Mat4::identity());
    graphics3d::MeshData3D blade;
    blade.positions = {{-0.09F, 0.0F, 0.0F}, {0.09F, 0.0F, 0.0F}, {0.0675F, 0.3F, 0.0F}, {-0.0675F, 0.3F, 0.0F}, {0.0F, kHeight, 0.0F}};
    blade.normals.assign(blade.positions.size(), {0.0F, 0.0F, 1.0F});
    blade.indices = {0, 1, 2, 0, 2, 3, 3, 2, 4};
    graphics3d::Material3D::Options options{.doubleSided = true};
    options.shader = fixture->engine().getService<graphics3d::Graphics3DPlugin>().getShaders().getSurface("foliage");
    graphics3d::Material3D grass = graphics3d::Material3D::create(options);
    grass.set("foliage_color", std::array{0.15F, 0.5F, 0.1F, 1.0F});
    grass.set("foliage_settings", std::array{1.0F, 0.0F, 0.0F, 0.0F});
    grass.set("foliage_bend", std::array{kHeight, 1.0F, 0.0F, 1.0F});

    graphics3d::Wind3D wind{.strength = 0.3F, .gustLength = 3.0F, .flutter = 0.0F};
    wind.benders.front() = {.center = {0.0F, 0.3F, 0.0F}, .radius = 1.3F};
    wind.writeTo(fixture->engine().getService<graphics3d::Renderer3D>());

    std::vector<math::Mat4> blades;
    for (int row = -4; row <= 4; ++row) {
        for (int column = -4; column <= 4; ++column) {
            const float turn = static_cast<float>((row * 2 + column + 15) % 5) * 0.35F - 0.7F;
            blades.push_back(placedAt({static_cast<float>(column) * 0.36F, 0.0F, static_cast<float>(row) * 0.36F}, math::Quat::fromAxisAngle(math::Vec3::up(), turn)));
        }
    }

    const graphics3d::MeshInstance3D meadow = world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), blade), .materials = {grass}});
    world->setBatch(meadow, blades);
    world->setTimeScale(0.0F);
    camera.position = {0.0F, 3.4F, 2.4F};
    camera.lookAt({0.1F, 0.2F, 0.1F});

    // The blades are a few pixels wide and their sway takes sines, so a pixel at an edge of a blade may fall to the ground behind it.
    expectScene("meadow", {.channel = 4, .allowedPixels = kLargeSize * kLargeSize / 50});
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuRenderer3DReferenceTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);

} // namespace haylen::gpu
