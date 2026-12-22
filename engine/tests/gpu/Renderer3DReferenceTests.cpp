#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ScreenReflections3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::gpu {

// Draws reference scenes with the 3D renderer of a real engine on the device of each graphics API, through a capture into a render target, and compares them with the references of `engine/tests/data/gpu/3d/`, which hold for every API: the materials of glTF files, the files of the core of glTF drawn through the models of the 3D graphics plugin, lamps, shadows, bloom, the curves of tone mapping, the light of a view in floats, cut and hashed alpha, weighted transparency, the frames of temporal antialiasing and of the reflections of the screen, subpixel morphological antialiasing and flat colors that match exactly. Every view keeps its light in half floats with one sample, so every device draws the same pixels, and each case names how far a device may draw apart from its reference and why.
class GpuRenderer3DReferenceTest : public ::testing::TestWithParam<Api> {
  protected:
    static constexpr int kSize = 64;
    static constexpr int kLargeSize = 128;

    // The frames that a view draws before a case reads the effects whose history gathers samples over the frames.
    static constexpr int kSettleFrames = 24;

    // The frames of a sequence that a case reads, each from a fresh engine, the first two and the last of the frames that settle the history.
    static constexpr std::array<int, 3> kSequenceFrames{1, 2, kSettleFrames};

    // The base color of the lit surfaces, an sRGB gray of 0.5, which is about 0.214 in linear light.
    static constexpr math::Color kGray{.r = 0.5F, .g = 0.5F, .b = 0.5F, .a = 1.0F};

    void SetUp() override {
        if (GetParam() == Api::None) {
            FAIL() << "The variable \"HAYLEN_TEST_GRAPHICS_API\" names no graphics API.";
        }

        errors = std::make_unique<test::LoggedErrors>();
        try {
            startEngine();
        } catch (const std::runtime_error& error) {
            if (test::GpuFixture::isApiRequired()) {
                FAIL() << "The device of \"" << core::EnumNames<Api>::name(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << error.what();
            }

            GTEST_SKIP() << "The device of \"" << core::EnumNames<Api>::name(GetParam()) << "\" cannot start on this machine: " << error.what();
        }

        const Device::FormatSupport& halves = fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float);
        if (!halves.render || !halves.blend || !halves.filter) {
            GTEST_SKIP() << "The device draws, blends or filters no half floats, which the views of the reference cases of 3D keep their light in.";
        }

        camera.position = {0.0F, 0.0F, 4.0F};
        camera.clearColor = math::Color::black();
        camera.colorFormat = Device::PixelFormat::Rgba16Float;
        camera.samples = 1;
        camera.post.toneMapping = "none";
    }

    // Whether the lights of 3D cast shadows on the device, which a driver of the table of driver issues keeps from them.
    static constexpr std::string_view kNoShadows = "The device breaks the comparisons of the shadow maps of 3D where a draw also reads their depths, which the capability \"depthReadsBesideComparisons\" tells, so its lights cast no shadows and its transmissive surfaces show no light behind them.";

    [[nodiscard]] bool castsShadows() const {
        return fixture->engine().getGraphics().getGpu().getCapabilities().depthReadsBesideComparisons;
    }

    // The world, the meshes and the engine with its device go before the surface they draw into.
    void TearDown() override {
        world.reset();
        nodesWorld.reset();
        model = {};
        target = {};
        fixture.reset();
        surface.reset();

        if (errors && !IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    void startEngine() {
        // clang-format off
        const auto makeDevice = [this]() -> std::unique_ptr<Device> {
            return test::GpuFixture::makeDevice(GetParam(), surface);
        };
        // clang-format on
        fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        ASSERT_TRUE(fixture->readShaders3D());
        useSize(kSize);
    }

    // Draws the next image of a sequence on a fresh engine, whose views count their frames, and with them the jitter and the noise of their effects, from the first, whatever frames the read of the image before drew while it waited.
    void restartEngine() {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        target = {};
        fixture.reset();
        surface.reset();
        startEngine();
    }

    void useSize(int side) {
        target = fixture->engine().getGraphics().createRenderTarget(side, side);
    }

    // A square of the side that faces the camera, with normals and texture coordinates that grow to the right and down.
    [[nodiscard]] graphics3d::Mesh3D makeQuad(float side) {
        const float half = side * 0.5F;
        graphics3d::MeshData3D data;
        data.positions = {{-half, -half, 0.0F}, {half, -half, 0.0F}, {half, half, 0.0F}, {-half, half, 0.0F}};
        data.normals.assign(4, {0.0F, 0.0F, 1.0F});
        data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        data.indices = {0, 1, 2, 0, 2, 3};
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    }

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

    [[nodiscard]] static math::Mat4 placedAt(math::Vec3 position, math::Quat rotation = math::Quat::identity(), float scale = 1.0F) {
        return math::Mat4::compose(position, rotation, {scale, scale, scale});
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

    // Adds every mesh of the default scene of the glTF file to the world at its node, through the placement, with the materials of the file.
    void addModel(std::span<const std::uint8_t> bytes, std::string_view name, const math::Mat4& placement) {
        const gltf::Document document = gltf::Reader::read(bytes, name);
        const gltf::Scene& scene = document.scenes.at(document.scene.value_or(0));
        for (const std::size_t index : scene.nodes) {
            const gltf::Node& node = document.nodes.at(index);
            if (!node.mesh) {
                continue;
            }

            for (const gltf::Mesh::Primitive& primitive : document.meshes.at(*node.mesh).primitives) {
                const graphics3d::Material3D material = makeMaterial(document, primitive.material);
                static_cast<void>(world->add({.mesh = makeMesh(document, primitive), .materials = {material}, .transform = placement * node.getLocalMatrix()}));
            }
        }
    }

    // The mesh of a primitive of triangles, with the normals, tangents and first texture coordinates that the file holds, and its vertices in order where it holds no indices.
    [[nodiscard]] graphics3d::Mesh3D makeMesh(const gltf::Document& document, const gltf::Mesh::Primitive& primitive) {
        graphics3d::MeshData3D data;
        data.positions = readVectors<math::Vec3, 3>(document, primitive.findAttribute("POSITION"));
        data.normals = readVectors<math::Vec3, 3>(document, primitive.findAttribute("NORMAL"));
        data.tangents = readVectors<math::Vec4, 4>(document, primitive.findAttribute("TANGENT"));
        data.uv0 = readVectors<math::Vec2, 2>(document, primitive.findAttribute("TEXCOORD_0"));

        if (primitive.indices) {
            data.indices = gltf::AccessorReader::readUnsigned(document, *primitive.indices);
        } else {
            data.indices.resize(data.positions.size());
            std::iota(data.indices.begin(), data.indices.end(), 0U);
        }

        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    }

    // The vectors of an accessor of the file, or none for an attribute that the primitive lacks.
    template <typename Vector, std::size_t Components> [[nodiscard]] static std::vector<Vector> readVectors(const gltf::Document& document, std::optional<std::size_t> accessor) {
        std::vector<Vector> vectors;
        if (!accessor) {
            return vectors;
        }

        const std::vector<float> values = gltf::AccessorReader::readFloats(document, *accessor);
        for (std::size_t index = 0; index + Components <= values.size(); index += Components) {
            if constexpr (Components == 2) {
                vectors.push_back({values[index], values[index + 1]});
            } else if constexpr (Components == 3) {
                vectors.push_back({values[index], values[index + 1], values[index + 2]});
            } else {
                vectors.push_back({values[index], values[index + 1], values[index + 2], values[index + 3]});
            }
        }

        return vectors;
    }

    // A material of the file: its factors, which glTF keeps in linear light, and its base color, metallic and roughness and normal textures.
    [[nodiscard]] graphics3d::Material3D makeMaterial(const gltf::Document& document, std::optional<std::size_t> index) {
        if (!index) {
            return graphics3d::Material3D::create();
        }

        const gltf::Material& source = document.materials.at(*index);
        const math::Vec4& factor = source.baseColorFactor;
        graphics3d::Material3D::Options options{.baseColor = math::Color::fromLinear({factor.x, factor.y, factor.z, factor.w}), .metallic = source.metallicFactor, .roughness = source.roughnessFactor, .normalScale = source.normalScale};
        options.baseColorTexture = makeTexture(document, source.baseColorTexture, graphics::Texture::ColorSpace::Srgb);
        options.metallicRoughnessTexture = makeTexture(document, source.metallicRoughnessTexture, graphics::Texture::ColorSpace::Linear);
        options.normalTexture = makeTexture(document, source.normalTexture, graphics::Texture::ColorSpace::Linear);
        return graphics3d::Material3D::create(options);
    }

    // A texture of the file that repeats, with linear filtering and mipmaps and one sample of anisotropic filtering, since devices take different counts of samples by default.
    [[nodiscard]] graphics::Texture makeTexture(const gltf::Document& document, const std::optional<gltf::Material::TextureInfo>& info, graphics::Texture::ColorSpace space) {
        if (!info) {
            return {};
        }

        const std::size_t source = document.textures.at(info->index).source.value();
        graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .anisotropy = 1, .colorSpace = space};
        options.setWrap(graphics::Texture::Wrap::Repeat);
        return fixture->engine().getGraphics().createTexture(document.decodeImage(source, graphics::Image::kMaxSide), options);
    }

    // Draws the world through the camera into the target in the frames of the count and in none after them, so the frames that wait for a read add no work to the GPU, and plays frames until the engine completed the last of them, since a device that compiles pipelines in the background shows a view only once they compiled.
    void drawFrames(int frames) {
        // clang-format off
        const auto scene = std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getFrameComposer().beginCapture(target);
            engine.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            engine.getFrameComposer().endCapture();
        }, frames);
        // clang-format on
        fixture->engine().getService<core::SceneManager>().replace(scene);
        EXPECT_TRUE(fixture->frameUntil([this, &scene] { return scene->hasDrawnItsFrames(fixture->engine()); })) << "The scene never drew its frames.";
    }

    // Reads the target as the view drew it in its frame of the count, from 1 for its first frame.
    [[nodiscard]] graphics::Image readScene(int frame) {
        drawFrames(frame);

        std::optional<graphics::Image> image;
        std::string failure;
        bool done = false;
        // The read ends with this call, so a read that the wait gave up on never writes into it later.
        const core::LifetimeSource reading;
        // clang-format off
        fixture->engine().getGraphics().readTarget(target, [&](std::optional<graphics::Image> read, const std::string& error) {
            image = std::move(read);
            failure = error;
            done = true;
        }, reading.getLifetime());
        // clang-format on
        EXPECT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the scene never finished.";
        if (!image) {
            ADD_FAILURE() << failure;
            return graphics::Image(1, 1, math::Color::transparent());
        }

        return std::move(*image);
    }

    // Reads the light of the target as the view drew it in its frame of the count, as `readScene` reads its image.
    [[nodiscard]] graphics::Device::TargetLight readLight(int frame) {
        drawFrames(frame);

        std::optional<graphics::Device::TargetLight> light;
        std::string failure;
        bool done = false;
        const core::LifetimeSource reading;
        // clang-format off
        fixture->engine().getGraphics().readTargetLight(target, [&](std::optional<graphics::Device::TargetLight> read, const std::string& error) {
            light = std::move(read);
            failure = error;
            done = true;
        }, reading.getLifetime());
        // clang-format on
        EXPECT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the light of the scene never finished.";
        if (!light) {
            ADD_FAILURE() << failure;
            return {};
        }

        return std::move(*light);
    }

    // Compares the image of the frame of the view with its reference `3d/<name>`.
    void expectScene(std::string_view name, test::ImageComparison::Tolerance tolerance, int frame = 3) {
        test::ImageComparison::expectReference(readScene(frame), std::format("3d/{}", name), tolerance);
    }

    // The white triangle whose sloped edges the cases of antialiasing smooth. Its edges run at slopes of -1/2, 3 and -1 in the pixels of the view, placed so that the center of every pixel lies at least 0.09 pixels from every edge under each of the 8 jitters. A GPU snaps each vertex to its grid of subpixels, which the Vulkan spec lets be as coarse as a sixteenth of a pixel, so an edge moves by less than 0.045 pixels and every GPU covers the same pixels.
    void addSlopedTriangle() {
        graphics3d::MeshData3D data;
        data.positions = {{-1.861790F, -0.303676F, 0.0F}, {-1.367202F, -1.787440F, 0.0F}, {2.094915F, 1.674677F, 0.0F}};
        data.indices = {0, 1, 2};
        addUnlit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data), math::Mat4::identity(), math::Color::white());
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

    // The glTF files of the core of the format, each drawn through a model of the 3D graphics plugin in the world of nodes whose render world the view draws.
    struct ModelCase {
        std::string_view name;
        std::span<const std::uint8_t> bytes;
    };

    // Makes the model of the glTF file as the asset `model3d` makes it, places it in a tree of a new world of nodes, whose render world the view then draws, and returns its root.
    nodes3d::Node3D placeModel(const ModelCase& file) {
        graphics3d::Graphics3DPlugin& graphics = fixture->engine().getService<graphics3d::Graphics3DPlugin>();
        const gltf::Document document = gltf::Reader::read(file.bytes, file.name);
        const Device::Capabilities& capabilities = fixture->engine().getGraphics().getGpu().getCapabilities();
        model = graphics3d::Graphics3DPlugin::createModel(fixture->engine().getGraphics(), graphics3d::ModelData3D::fromGltf(document, capabilities));
        nodesWorld = fixture->engine().getService<nodes::NodesPlugin>().createWorld();
        world = graphics.getRenderWorld(*nodesWorld);
        return graphics.instantiate(model, *nodesWorld->getTree<nodes3d::NodeTree3D>(), {}, {});
    }

    // The box of every mesh of the model at its node in the rest of the file.
    [[nodiscard]] math::Box3D getModelBox() const {
        const std::span<const graphics3d::ModelData3D::Node> nodes = model.getNodes();
        std::optional<math::Box3D> box;
        for (const graphics3d::ModelData3D::Node& node : nodes) {
            if (!node.mesh) {
                continue;
            }

            math::Mat4 placement = node.transform.toMatrix();
            for (std::optional<std::size_t> parent = node.parent; parent; parent = nodes[*parent].parent) {
                placement = nodes[*parent].transform.toMatrix() * placement;
            }

            const math::Box3D placed = model.getMeshes()[*node.mesh].getBox().transformed(placement);
            box = box ? box->merged(placed) : placed;
        }

        EXPECT_TRUE(box.has_value()) << "The model has no mesh to frame.";
        return box.value_or(math::Box3D{});
    }

    // Points the camera at the middle of the box of the model from the direction, far enough that the sphere around the box fills the view.
    void frameModel(math::Vec3 direction) {
        const math::Box3D box = getModelBox();
        const math::Vec3 center = box.getCenter();
        const float radius = std::sqrt(box.getHalfExtents().getLengthSquared());
        const float distance = radius / std::sin(camera.fieldOfView * 0.5F);
        camera.position = center + direction.getNormalized() * distance;
        camera.lookAt(center);
    }

    // A sun from the upper left and the front with a dim sky, as the cases of materials light their models.
    void addStudioLights() {
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.5F, -0.5F, -1.0F}.getNormalized()}));
        static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Ambient, .intensity = 0.4F}));
        camera.post.toneMapping = "agx";
    }

    // Holds the animator that the model gives its root at the time in seconds, so every device draws one pose.
    void holdAnimation(const nodes3d::Node3D& root, float time) {
        const animation3d::Animation3DPlugin& animation = fixture->engine().getService<animation3d::Animation3DPlugin>();
        animation3d::Animator3D animator(root.findComponent(animation.getAnimatorType()));
        animator.setPaused(true);
        animator.setTime(time);
    }

    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<test::OffscreenSurface> surface;
    std::unique_ptr<test::EngineFixture> fixture;
    graphics::RenderTarget target;
    graphics3d::Camera3D camera;
    std::shared_ptr<graphics3d::RenderWorld3D> world = std::make_shared<graphics3d::RenderWorld3D>();
    std::shared_ptr<nodes::World> nodesWorld;
    graphics3d::Model3D model;
};

// The grid of 7 by 7 spheres of the glTF file, with metalness growing up the rows and roughness along the columns, under a sun from the upper left and the front and a dim sky, through the curve of AgX.
TEST_P(GpuRenderer3DReferenceTest, DrawsTheGridOfMaterialsOfAGltfFile) {
    useSize(kLargeSize);
    addModel(core::EmbeddedFiles::getMaterialGridModel(), "material-grid.glb", math::Mat4::identity());
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.5F, -0.5F, -1.0F}.getNormalized()}));
    static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Ambient, .intensity = 0.4F}));
    camera.position = {3.75F, 3.75F, 9.5F};
    camera.post.toneMapping = "agx";

    // Every lit pixel takes its light through the math functions of the GPU, whose last bits differ between devices, and the highlights of the smooth metals, a few pixels wide, may move by a pixel.
    expectScene("material-grid", {.channel = 4, .allowedPixels = kLargeSize * kLargeSize / 50});
}

// The cube of the glTF file with its grid of colors, its metal and roughness in bands and its normal map of domes, turned to show three faces under a sun from the upper left and a dim sky.
TEST_P(GpuRenderer3DReferenceTest, DrawsTheTexturesOfTheMaterialOfAGltfFile) {
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), 0.6F) * math::Quat::fromAxisAngle(math::Vec3::right(), 0.45F);
    addModel(core::EmbeddedFiles::getTexturedMaterialsModel(), "textured-materials.glb", placedAt({}, turn, 2.0F));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.6F, -0.5F, -1.0F}.getNormalized()}));
    static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Ambient, .intensity = 0.3F}));
    camera.post.toneMapping = "agx";

    // Each GPU picks the mip levels of the faces that lean away and blends their texels with its own precision, and the domes of the normal map turn small differences of the normals into differences of light.
    expectScene("textured-materials", {.channel = 6, .allowedPixels = kSize * kSize / 50});
}

// A gray wall lit by a warm point light on the upper left and a cool spot light on the right, whose cone ends in a soft edge.
TEST_P(GpuRenderer3DReferenceTest, LightsAWallWithAPointLightAndASpotLight) {
    addLit(makeQuad(20.0F), math::Mat4::identity());
    static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Point, .color = math::Color::fromHex(0xFFC890FFU), .intensity = 3.0F, .position = {-1.2F, 0.8F, 1.0F}, .range = 100.0F}));
    static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Spot, .color = math::Color::fromHex(0x90B8FFFFU), .intensity = 24.0F, .position = {1.2F, -0.4F, 2.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 100.0F, .innerConeAngle = 0.15F, .outerConeAngle = 0.35F}));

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

    static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Spot, .intensity = 32.0F * math::Math::kPi, .position = {0.5F, 4.0F, 0.3F}, .direction = {0.0F, -1.0F, 0.0F}, .range = 100.0F, .outerConeAngle = 1.2F, .castsShadows = true}));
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
    target = fixture->engine().getGraphics().createRenderTarget(kSize, kSize, {}, {.colors = {Device::PixelFormat::Rgba16Float}});
    addLit(makeQuad(20.0F), math::Mat4::identity());
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.0F, -0.5F, -1.0F}.getNormalized()}));
    static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Point, .intensity = 0.6F, .position = {0.8F, 0.6F, 0.7F}, .range = 100.0F}));
    camera.outputColorSpace = graphics::Texture::ColorSpace::Linear;

    // Half floats keep about a thousandth of each value, and the math of each GPU adds its last bits, so a pixel may differ by a hundredth of its light, a little more where the falloff of the lamp is steepest.
    test::ImageComparison::expectLightReference(readLight(3), "3d/linear-light", {.relative = 0.01F, .allowedPixels = kSize * kSize / 100});
}

// A white surface cut by the alpha of a texture that fades across it, turned so its cut runs at a slant. The fade takes one step of alpha in each of its 256 texels, so a texel spans about a pixel and the weights of the filter, which a GPU rounds to as few as 16 steps between two texels, move the cut by far less than a pixel.
TEST_P(GpuRenderer3DReferenceTest, CutsAMaskedSurfaceAtItsAlpha) {
    constexpr int kSteps = 256;
    graphics::Image ramp(kSteps, 1, math::Color::white());
    for (int x = 0; x < kSteps; ++x) {
        const float alpha = static_cast<float>(kSteps - 1 - x) / static_cast<float>(kSteps - 1);
        ramp.setPixel(x, 0, {1.0F, 1.0F, 1.0F, alpha});
    }
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(ramp, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const graphics3d::Material3D cut = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = texture, .alphaMode = graphics3d::Material3D::AlphaMode::Mask, .alphaCutoff = 0.5F});
    static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {cut}, .transform = placedAt({}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.4F))}));

    // The surface keeps its flat color, and only the pixels whose centers lie where the filtered alpha meets the cutoff may fall on the other side of the cut.
    expectScene("alpha-mask", {.channel = 1, .allowedPixels = kSize / 2});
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
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 8.0F;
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

// The triangles, the strip and the fan of the file of the modes of primitives, each a fan of points on a circle at its own depth, seen from the front and the right, while its points, lines, line loop and line strip draw nothing until the renderer draws lines and points.
TEST_P(GpuRenderer3DReferenceTest, DrawsThePrimitiveModesOfAGltfFile) {
    static_cast<void>(placeModel({"primitive-modes.gltf", core::EmbeddedFiles::getPrimitiveModesModel()}));
    addStudioLights();
    frameModel({0.8F, 0.5F, 1.0F});

    // The lit faces take their light through the math functions of each GPU, whose last bits differ, and the edges of the fans may cover a pixel more or less.
    expectScene("gltf-primitive-modes", {.channel = 4, .allowedPixels = kSize * kSize / 50});
}

// The mesh of the file of the types of accessors, whose normalized integers, interleaved views and sparse values the model reads into one shape, seen from the front.
TEST_P(GpuRenderer3DReferenceTest, DrawsTheAccessorsOfEveryTypeOfAGltfFile) {
    static_cast<void>(placeModel({"accessor-types.gltf", core::EmbeddedFiles::getAccessorTypesModel()}));
    addStudioLights();
    frameModel({0.0F, 0.0F, 1.0F});

    expectScene("gltf-accessor-types", {.channel = 4, .allowedPixels = kSize * kSize / 50});
}

// The squares of the file of samplers, which show its pictures through the nearest and linear filters, every filter of mipmaps and the clamp, mirror and repeat wraps of each axis, with a masked and a blended material.
TEST_P(GpuRenderer3DReferenceTest, SamplesTheTexturesOfAGltfFileThroughItsSamplers) {
    useSize(kLargeSize);
    static_cast<void>(placeModel({"samplers.gltf", core::EmbeddedFiles::getSamplersModel()}));
    addStudioLights();
    frameModel({0.0F, 0.0F, 1.0F});

    // Each GPU blends the texels of the linear filters and of the mipmaps with its own precision, and the nearest filter may take the neighbor texel where a pixel falls on the edge of two.
    expectScene("gltf-samplers", {.channel = 6, .allowedPixels = kLargeSize * kLargeSize / 50});
}

// A gray floor seen through the first camera of the file of cameras and lights, which its point light, its spot light and its sun light through the `light3d` components of the model.
TEST_P(GpuRenderer3DReferenceTest, LooksThroughTheCameraOfAGltfFileUnderItsLights) {
    const nodes3d::Node3D root = placeModel({"camera-light.gltf", core::EmbeddedFiles::getCameraLightModel()});
    addLit(makeFloor(), placedAt({0.0F, -1.0F, 0.0F}));
    fixture->frames(1);

    graphics3d::Graphics3DPlugin& graphics = fixture->engine().getService<graphics3d::Graphics3DPlugin>();
    const std::vector<nodes3d::Node3D> nodes = root.getChildren();
    ASSERT_FALSE(nodes.empty());
    const nodes::Component lens = nodes[0].findComponent(graphics.getCameraType());
    ASSERT_TRUE(lens.isValid());

    // The view keeps the light in half floats with one sample, as every case does, and takes the lens and the place of the camera of the file.
    const graphics3d::Camera3D settings = camera;
    camera = graphics.getCamera(lens);
    camera.clearColor = settings.clearColor;
    camera.colorFormat = settings.colorFormat;
    camera.samples = settings.samples;
    camera.post.toneMapping = "agx";

    // The falloff of the point light and the soft edge of the cone take the last bits of the math of each GPU.
    expectScene("gltf-camera-light", {.channel = 4, .allowedPixels = kSize * kSize / 50});
}

// The mesh of the file of morph targets held in the middle of its animation of weights, so the shape of every target shows in the pose.
TEST_P(GpuRenderer3DReferenceTest, DrawsTheMorphTargetsOfAGltfFile) {
    const nodes3d::Node3D root = placeModel({"morph.glb", core::EmbeddedFiles::getMorphModel()});
    holdAnimation(root, 0.5F);
    addStudioLights();
    frameModel({0.0F, 0.0F, 1.0F});

    expectScene("gltf-morph", {.channel = 4, .allowedPixels = kSize * kSize / 50});
}

// The skinned character of the file held in the middle of its wave, so its joints bend the body as the skin of the file weighs them.
TEST_P(GpuRenderer3DReferenceTest, DrawsTheSkinOfACharacterOfAGltfFile) {
    useSize(kLargeSize);
    const nodes3d::Node3D root = placeModel({"character.glb", core::EmbeddedFiles::getCharacterModel()});
    holdAnimation(root, 0.5F);
    addStudioLights();
    frameModel({0.3F, 0.2F, 1.0F});

    // The bent vertices go through the palette of the joints, whose sums differ in their last bits between GPUs, so the outline may move by a pixel.
    expectScene("gltf-skin", {.channel = 4, .allowedPixels = kLargeSize * kLargeSize / 50});
}

// The nodes of the file of the hierarchy, each placed by the transforms of its parents, with a mirrored node and two nodes that share a mesh.
TEST_P(GpuRenderer3DReferenceTest, PlacesTheNodesOfTheHierarchyOfAGltfFile) {
    static_cast<void>(placeModel({"hierarchy.glb", core::EmbeddedFiles::getHierarchyModel()}));
    addStudioLights();
    frameModel({0.4F, 0.5F, 1.0F});

    expectScene("gltf-hierarchy", {.channel = 4, .allowedPixels = kSize * kSize / 50});
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuRenderer3DReferenceTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);

} // namespace haylen::gpu
