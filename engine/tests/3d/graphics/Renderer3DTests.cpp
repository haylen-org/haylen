#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/DecalAtlas3D.hpp"
#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/ShadowMaps3D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/AmbientOcclusion3D.hpp"
#include "haylen/3d/graphics/Anchor3D.hpp"
#include "haylen/3d/graphics/Antialiasing3D.hpp"
#include "haylen/3d/graphics/Bloom3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/ColorLook3D.hpp"
#include "haylen/3d/graphics/ColorVision3D.hpp"
#include "haylen/3d/graphics/DecalInstance3D.hpp"
#include "haylen/3d/graphics/DepthOfField3D.hpp"
#include "haylen/3d/graphics/EyeDome3D.hpp"
#include "haylen/3d/graphics/FlashReduction3D.hpp"
#include "haylen/3d/graphics/FogVolumeInstance3D.hpp"
#include "haylen/3d/graphics/Glitch3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/ImageLayout3D.hpp"
#include "haylen/3d/graphics/Lens3D.hpp"
#include "haylen/3d/graphics/LensFlares3D.hpp"
#include "haylen/3d/graphics/LightProbeGridInstance3D.hpp"
#include "haylen/3d/graphics/LightmapBake3D.hpp"
#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/Lines3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshPool3D.hpp"
#include "haylen/3d/graphics/PathTracing3D.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/3d/graphics/Posterize3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/ReflectionProbeInstance3D.hpp"
#include "haylen/3d/graphics/RenderSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/graphics/Sprite3D.hpp"
#include "haylen/3d/graphics/Text3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/ColorVision.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/DualQuat.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec4.hpp"
#include "math/HalfFloat.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/FailingSource.hpp"
#include "support/LogListener.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics3d {

// Draws render worlds through cameras on the null device: the passes of a view and of its image on its destination, culling, the lights of a view, the order of the draws, what reaches the GPU, the skinned and morphed meshes, the effects of the views, the convention of depth of each device and the frames that repeat.
class Renderer3DTest : public ::testing::Test {
  protected:
    // The floats of an instance record that hold its place along x in this frame and in the one before, its custom data and that name the directory of its palette and morph weights in the deformation image of its world.
    static constexpr std::size_t kCustomDataFloat = 28;
    static constexpr std::size_t kDirectoryFloat = 32;
    static constexpr std::size_t kPlaceFloat = 3;
    static constexpr std::size_t kPreviousPlaceFloat = 19;
    static constexpr std::size_t kFirstAttributeFloat = 33;
    static constexpr std::size_t kAttributeCountFloat = 34;

    // The draws that clear the four cascades of a sun in a pass of the atlas that keeps the tiles of spot and point lights.
    static constexpr int kCascadeClears = 4;

    // A part without instances that loads for the given frames of the views that draw it.
    class LoadingPart final : public RenderWorld3D::Part {
      public:
        explicit LoadingPart(int value) noexcept : frames(value) {}

        void prepare(RenderWorld3D&) override {
            ++prepared;
        }

        [[nodiscard]] bool isLoading() const noexcept override {
            return prepared < frames;
        }

        void leave(RenderWorld3D&) noexcept override {}

        int frames = 0;
        int prepared = 0;
    };

    // An effect that keeps what each run handed it and declares that it reads the motion and the light of the frame before and writes the channels and images of its outputs, without drawing.
    class RecordingEffect final : public ViewEffect3D {
      public:
        explicit RecordingEffect(Outputs written, Needs read = {}) : outputs(written), needs(read) {}

        [[nodiscard]] Support getSupport(Tier3D, const gpu::Device::Capabilities&) const override {
            return support;
        }
        [[nodiscard]] Needs getNeeds(Tier3D, const gpu::Device::Capabilities&) const override {
            return needs;
        }
        [[nodiscard]] Outputs getOutputs(Tier3D, const gpu::Device::Capabilities&) const override {
            return outputs;
        }

        bool render(const Surfaces& surfaces) override {
            ++runs;
            if (fails) {
                throw std::runtime_error("The recording effect fails.");
            }

            width = surfaces.width;
            height = surfaces.height;
            view = surfaces.view;
            reconstruction = surfaces.eyes.front().reconstruction;
            viewMatrix = surfaces.eyes.front().viewMatrix;
            previousViewMatrix = surfaces.previousEyes.empty() ? math::Mat4::identity() : surfaces.previousEyes.front().viewMatrix;
            images = surfaces.depth.isValid() && surfaces.normals.isValid() && surfaces.occlusion.isValid();
            motion = surfaces.motion.isValid() && surfaces.previousDepth.isValid();
            previousLight = surfaces.previousLight.isValid();
            history = surfaces.history;
            stillFrames = surfaces.stillFrames;
            contactLights = surfaces.contactLights.size();
            tile = surfaces.tile;
            frame = surfaces.frame;
            if (tile.reach > 0) {
                tiles.push_back({.x = tile.x, .y = tile.y, .width = surfaces.width, .height = surfaces.height, .reach = tile.reach, .capture = tile.capture});
            }

            return false;
        }

        [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override {
            return {std::format("The recording effect reads {} pixels around each pixel.", reach)};
        }

        Outputs outputs;
        Needs needs;
        Support support;
        bool fails = false;
        int runs = 0;
        int width = 0;
        int height = 0;
        std::size_t view = 0;
        Reconstruction reconstruction;
        math::Mat4 viewMatrix;
        math::Mat4 previousViewMatrix;
        bool images = false;
        bool motion = false;
        bool previousLight = false;
        bool history = false;
        std::uint64_t stillFrames = 0;
        std::size_t contactLights = 0;
        ViewTile3D tile;
        std::uint64_t frame = 0;

        // The tiles of captures that the effect drew, each with the size of its view in place of the size of the whole image.
        std::vector<ViewTile3D> tiles;
    };

    // An antialiasing that records what each run handed it, which asks for the motion of the G-buffer and a jitter of its own, and returns the light of the view while it settles, so its jitter turns in every frame. With `keepsAfter` set, it stops settling once the view held still for that many frames, as a method that keeps its image does, and with `enlarges` set it upscales and returns its output.
    class RecordingAntialiasing final : public Antialiasing3D {
      public:
        [[nodiscard]] Support getSupport(Tier3D, const gpu::Device::Capabilities&) const override {
            return {};
        }
        [[nodiscard]] Needs getNeeds(Tier3D, const gpu::Device::Capabilities&) const override {
            return {.motion = true, .jitter = true, .upscales = enlarges};
        }
        [[nodiscard]] math::Vec2 getJitter(std::uint64_t frame, float enlargement) const override {
            enlarged = enlargement;
            return frame % 2 == 0 ? math::Vec2{0.25F, -0.25F} : math::Vec2{-0.25F, 0.25F};
        }

        Result render(const Frame& frame) override {
            ++runs;
            images = frame.light.isValid() && frame.output.isValid() && frame.motion.isValid() && frame.depth.isValid();
            jitter = frame.jitter;
            previousJitter = frame.previousJitter;
            history = frame.history;
            light = frame.light;
            stillFrames = frame.stillFrames;
            size = {frame.width, frame.height};
            outputSize = {frame.outputWidth, frame.outputHeight};
            const bool keeps = keepsAfter > 0 && frame.stillFrames >= keepsAfter;
            return {.light = enlarges ? frame.output : frame.light, .settling = !keeps};
        }

        [[nodiscard]] std::vector<std::string> getTileChanges(int) const override {
            return {};
        }

        std::uint64_t keepsAfter = 0;
        bool enlarges = false;
        mutable float enlarged = 0.0F;
        std::pair<int, int> size;
        std::pair<int, int> outputSize;
        int runs = 0;
        bool images = false;
        std::uint64_t stillFrames = 0;
        math::Vec2 jitter;
        math::Vec2 previousJitter;
        bool history = false;
        gpu::Device::Image light;
    };

    // An antialiasing whose jitter tells the frame it was asked for, which records the jitter of each run by the slot of its view and settles in every frame, so its jitter turns in every frame.
    class JitterRecording final : public Antialiasing3D {
      public:
        [[nodiscard]] static math::Vec2 getJitterOf(std::uint64_t frame) {
            return {static_cast<float>(frame % 8) * 0.05F - 0.2F, static_cast<float>(frame % 3) * 0.1F - 0.1F};
        }

        [[nodiscard]] Support getSupport(Tier3D, const gpu::Device::Capabilities&) const override {
            return {};
        }
        [[nodiscard]] Needs getNeeds(Tier3D, const gpu::Device::Capabilities&) const override {
            return {.jitter = true};
        }
        [[nodiscard]] math::Vec2 getJitter(std::uint64_t frame, float) const override {
            return getJitterOf(frame);
        }

        Result render(const Frame& frame) override {
            jitters[frame.view].push_back(frame.jitter);
            return {.light = frame.light, .settling = true};
        }

        [[nodiscard]] std::vector<std::string> getTileChanges(int) const override {
            return {};
        }

        std::map<std::size_t, std::vector<math::Vec2>> jitters;
    };

    // An effect of the lens that records what each run handed it, which asks for the G-buffer that the options name and returns the light it took or writes into its output.
    class RecordingPostEffect final : public PostEffect3D {
      public:
        explicit RecordingPostEffect(Needs read, bool writes, Stage place = Stage::Lens) : needs(read), writesOutput(writes), stage(place) {}

        [[nodiscard]] Support getSupport(Tier3D, const gpu::Device::Capabilities&) const override {
            return {};
        }
        [[nodiscard]] Needs getNeeds(Tier3D, const gpu::Device::Capabilities&) const override {
            return needs;
        }
        [[nodiscard]] Stage getStage() const noexcept override {
            return stage;
        }

        void checkSettings(const PostSettings3D&) const override {}

        Result render(const Frame& frame) override {
            ++runs;
            name = frame.name;
            settings = frame.settings;
            light = frame.light;
            output = frame.output;
            gBuffer = frame.depth.isValid() && frame.normals.isValid();
            tile = frame.tile;
            size = {frame.width, frame.height};
            history = frame.history;
            projection = frame.eyes.front().projection;
            return {.light = writesOutput ? frame.output : frame.light, .settling = false};
        }

        [[nodiscard]] std::vector<std::string> getTileChanges(int, const PostSettings3D&) const override {
            return {};
        }

        Needs needs;
        bool writesOutput = false;
        Stage stage = Stage::Lens;
        int runs = 0;
        std::string name;
        PostSettings3D settings;
        gpu::Device::Image light;
        gpu::Device::Image output;
        bool gBuffer = false;
        ViewTile3D tile;
        std::pair<int, int> size;
        bool history = false;
        math::Mat4 projection;
    };

    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        MeshData3D data;
        data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
        data.indices = {0, 1, 2};
        mesh = Mesh3D::create(fixture.engine().getGraphics(), data);
        camera.position = {0.0F, 0.0F, 10.0F};
    }

    // A triangle whose top vertex follows joint 1 of a skin of two joints and a morph target lifts it, as a figure that bends and changes its shape.
    [[nodiscard]] Mesh3D makeDeformed() {
        MeshData3D data;
        data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
        data.indices = {0, 1, 2};
        data.joints = {{0, 0, 0, 0}, {0, 0, 0, 0}, {1, 0, 0, 0}};
        data.weights.assign(3, {1.0F, 0.0F, 0.0F, 0.0F});
        data.morphTargets = {{.name = "lift", .positions = {{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 0.25F, 0.0F}}}};
        return Mesh3D::create(fixture.engine().getGraphics(), data);
    }

    // The directories of the records of the last write of a vertex buffer of the frame that holds exactly `count` records from its start.
    [[nodiscard]] std::vector<float> getDirectories(std::size_t count) {
        return getRecordFloats(count, kDirectoryFloat);
    }

    // One float of each record of the last write of a vertex buffer of the frame that holds exactly `count` records from its start.
    [[nodiscard]] std::vector<float> getRecordFloats(std::size_t count, std::size_t index) {
        std::vector<float> directories;
        for (const gpu::NullDevice::WrittenBuffer& write : getGpu().getLastBufferWrites()) {
            if (write.offset != 0 || write.bytes.size() != count * Renderer3D::kInstanceRecordSize) {
                continue;
            }

            directories.clear();
            for (std::size_t record = 0; record < count; ++record) {
                float directory = 0.0F;
                std::memcpy(&directory, write.bytes.data() + record * Renderer3D::kInstanceRecordSize + index * sizeof(float), sizeof(float));
                directories.push_back(directory);
            }
        }

        return directories;
    }

    // The places of the records of a run in the buffer of the world, which the last frame wrote into the stream of a view as indices of 4 bytes.
    [[nodiscard]] std::vector<std::uint32_t> getRunPlaces(std::size_t count) {
        std::vector<std::uint32_t> places;
        for (const gpu::NullDevice::WrittenBuffer& write : getGpu().getLastBufferWrites()) {
            if (write.offset != 0 || write.bytes.size() != count * sizeof(std::uint32_t)) {
                continue;
            }

            places.resize(count);
            std::memcpy(places.data(), write.bytes.data(), write.bytes.size());
        }

        return places;
    }

    // The texels of the deformation image of the world that the last frame wrote from its first row, four floats each.
    [[nodiscard]] std::vector<std::array<float, 4>> getDeformTexels() {
        std::vector<std::array<float, 4>> texels;
        for (const gpu::NullDevice::WrittenRegion& write : getGpu().getLastWrites()) {
            if (write.region.x != 0 || write.region.y != 0 || write.region.width != Mesh3D::kDeformationWidth) {
                continue;
            }

            texels.resize(write.pixels.size() / sizeof(std::array<float, 4>));
            std::memcpy(texels.data(), write.pixels.data(), texels.size() * sizeof(std::array<float, 4>));
        }

        return texels;
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<graphics3d::Renderer3D>();
    }

    // The debug groups around each pass of the last frame, in the order of the passes.
    [[nodiscard]] std::vector<std::string> getPassGroups() {
        std::vector<std::string> groups;
        for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
            groups.push_back(pass.groups);
        }

        return groups;
    }

    [[nodiscard]] gpu::NullDevice& getGpu() {
        return fixture.device().getGpu();
    }

    [[nodiscard]] static math::Mat4 placedAt(math::Vec3 position) {
        return math::Mat4::compose(position, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    }

    // A triangle of the size in the buffers of the pool.
    [[nodiscard]] Mesh3D makePooled(const MeshPool3D& pool, float size) {
        MeshData3D data;
        data.positions = {{0.0F, 0.0F, 0.0F}, {size, 0.0F, 0.0F}, {0.0F, size, 0.0F}};
        data.indices = {0, 1, 2};
        return Mesh3D::create(fixture.engine().getGraphics(), data, {.pool = &pool});
    }

    MeshInstance3D addAt(math::Vec3 position, const Material3D& material) {
        return world->add({.mesh = mesh, .materials = {material}, .transform = placedAt(position)});
    }

    // Draws the scene in every frame from now on.
    void drawEachFrame(std::function<void(core::Engine&)> draw) {
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>(std::move(draw)));
    }

    void renderWorldEachFrame() {
        // clang-format off
        drawEachFrame([this](core::Engine& engine) {
            if (shown) {
                engine.getService<graphics3d::Renderer3D>().render(world, camera);
            }
        });
        // clang-format on
    }

    // Renders the world in every frame, after a capture that clears the target in the frames that `draws` holds for, both of which outlive the frames of the test.
    void drawWithTarget(const graphics::RenderTarget& target, const bool& draws) {
        // clang-format off
        drawEachFrame([this, &target, &draws](core::Engine& engine) {
            if (draws) {
                engine.getFrameComposer().beginCapture(target);
                engine.getFrameComposer().endCapture();
            }

            getRenderer().render(world, camera);
        });
        // clang-format on
    }

    // The passes of the last frame that drew the skies and the light of the environments.
    [[nodiscard]] int countEnvironmentPasses() {
        const std::vector<gpu::NullDevice::PassRecord>& passes = getGpu().getLastFrame().passes;
        return static_cast<int>(std::ranges::count_if(passes, [](const gpu::NullDevice::PassRecord& pass) { return pass.groups.find("haylen-environments3d") != std::string::npos; }));
    }

    test::EngineFixture fixture;
    Mesh3D mesh;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();

    // Whether the frames of `renderWorldEachFrame` draw the world.
    bool shown = true;
};

TEST_F(Renderer3DTest, DrawsAViewIntoItsImageAndThenOntoTheScreen) {
    const Material3D material = Material3D::create();
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, material));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, material));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, material));
    renderWorldEachFrame();
    fixture.frames(2);

    // The view draws its samples, the three instances of one mesh and one material in one draw, a pass resolves them into its image, and the screen draws the image.
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 3U);
    EXPECT_FALSE(frame.passes[0].swapchain);
    EXPECT_EQ(frame.passes[0].draws, 1);
    EXPECT_EQ(frame.passes[0].instances, 3);
    EXPECT_FALSE(frame.passes[1].swapchain);
    EXPECT_EQ(frame.passes[1].draws, 1);
    EXPECT_TRUE(frame.passes[2].swapchain);
    EXPECT_EQ(frame.passes[2].draws, 1);

    const Renderer3D::Stats& stats = getRenderer().getStats();
    EXPECT_EQ(stats.views, 1U);
    EXPECT_EQ(stats.passes, 2U);
    EXPECT_EQ(stats.drawCalls, 3U);
    EXPECT_EQ(stats.instances, 3U);
    EXPECT_EQ(stats.pipelineChanges, 1U);

    debug::Counters counters;
    fixture.engine().getFrameComposer().reportStats(counters);
    EXPECT_EQ(counters.get("views3D"), 1U);
    EXPECT_EQ(counters.get("instances3D"), 3U);
}

TEST_F(Renderer3DTest, SkipsWhatTheCameraCannotSee) {
    const Material3D material = Material3D::create();
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, material));
    static_cast<void>(addAt({0.0F, 0.0F, 20.0F}, material));
    const MeshInstance3D hidden = addAt({0.5F, 0.0F, 0.0F}, material);
    world->setVisible(hidden, false);
    const MeshInstance3D elsewhere = addAt({-0.5F, 0.0F, 0.0F}, material);
    world->setLayers(elsewhere, 2);
    camera.layers = 1;
    renderWorldEachFrame();
    fixture.frames(1);

    const Renderer3D::Stats& stats = getRenderer().getStats();
    EXPECT_EQ(stats.instances, 1U);
    EXPECT_EQ(stats.culled, 1U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
}

// An instance that the clip planes cut away draws nothing, one that they cross draws with a program that cuts, and one that they keep whole shares the program of the surfaces without planes.
TEST_F(Renderer3DTest, DrawsOnlyWhatTheClipPlanesKeep) {
    struct Case {
        std::vector<math::Plane3D> planes;
        ClipPlanes3D::Mode mode;
        int instances;
        int draws;
    };

    const Material3D material = Material3D::create();
    for (const float x : {-2.0F, 0.0F, 2.0F}) {
        static_cast<void>(addAt({x, 0.0F, 0.0F}, material));
    }

    const math::Plane3D right{.normal = {1.0F, 0.0F, 0.0F}};
    const math::Plane3D top{.normal = {0.0F, 1.0F, 0.0F}, .distance = 5.0F};
    const std::array<Case, 4> cases{{
        {{}, ClipPlanes3D::Mode::Union, 3, 1},
        {{right}, ClipPlanes3D::Mode::Union, 2, 2},
        {{right, top}, ClipPlanes3D::Mode::Union, 0, 0},
        {{right, top}, ClipPlanes3D::Mode::Intersection, 2, 2},
    }};
    renderWorldEachFrame();
    for (const Case& cut : cases) {
        camera.clipPlanes = cut.planes;
        camera.clipMode = cut.mode;
        fixture.frames(1);
        EXPECT_EQ(getRenderer().getStats().instances, static_cast<std::size_t>(cut.instances));
        EXPECT_EQ(getRenderer().getStats().pipelineChanges, static_cast<std::size_t>(cut.draws));
    }
}

// A cap closes the cut of a whole batch with two draws, one that marks where its copies are solid and the face, whatever the count of the copies, and only for an eye on the side that the plane cut away, without allocating in a frame that repeats the one before it.
TEST_F(Renderer3DTest, ClosesTheCutOfABatchWithTwoDraws) {
    Material3D::Options options;
    options.clipCap = Material3D::ClipCap{.closes = true};
    const MeshInstance3D row = addAt({0.0F, 0.0F, 0.0F}, Material3D::create(options));
    world->setBatch(row, std::vector{placedAt({-0.2F, 0.0F, 0.0F}), placedAt({0.0F, 0.0F, 0.0F}), placedAt({0.2F, 0.0F, 0.0F})});
    // clang-format off
    const auto countDraws = [this](float side) {
        camera.clipPlanes = {{.normal = {0.0F, 0.0F, side}}};
        fixture.frames(2);
        return getGpu().getLastFrame().passes[0].draws;
    };
    // clang-format on
    renderWorldEachFrame();
    EXPECT_EQ(countDraws(1.0F), 1);
    EXPECT_EQ(countDraws(-1.0F), 3);

    fixture.frames(5);
    const test::AllocationTracker closed;
    fixture.frames(10);
    const std::size_t drawn = closed.getTotal();
    drawEachFrame([](core::Engine&) {});
    fixture.frames(5);
    const test::AllocationTracker nothing;
    fixture.frames(10);
    EXPECT_EQ(drawn, nothing.getTotal());
}

// The cap of a clip group closes the solid members and leaves a glow, a sprite and a material that asks for it open, which would otherwise wear a flat plate over their cuts, and the faces that stay open in a mesh with a solid part mark no body.
TEST_F(Renderer3DTest, ClosesOnlyTheSolidMembersOfAClipGroup) {
    const ClipGroup3D group = world->addClipGroup({.planes = {{.normal = {0.0F, 0.0F, -1.0F}}}, .cap = Material3D::create({})});
    const MeshInstance3D member = addAt({0.0F, 0.0F, 0.0F}, Material3D::create({}));
    world->joinClipGroup(member, group);
    renderWorldEachFrame();
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 3);

    const Material3D open = Material3D::create({.clipCap = Material3D::ClipCap{}});
    for (const Material3D& look : {Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .depthWrite = Material3D::DepthWrite::Never}), open}) {
        world->setMaterials(member, {look});
        fixture.frames(2);
        EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
    }

    MeshData3D halves = Primitives3D::box({});
    const auto half = static_cast<std::uint32_t>(halves.indices.size() / 2);
    halves.submeshes = {{.firstIndex = 0, .indexCount = half}, {.firstIndex = half, .indexCount = half, .material = 1}};
    world->setMesh(member, Mesh3D::create(fixture.engine().getGraphics(), halves));
    world->setMaterials(member, {Material3D::create({}), open});
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 4);

    world->remove(member);
    const graphics::Texture picture = fixture.engine().getGraphics().createTexture(graphics::Image(2, 2), {});
    const std::shared_ptr<Sprite3D> sprite = fixture.engine().getService<Graphics3DPlugin>().createSprite({.texture = picture});
    world->addPart(sprite);
    sprite->setClipGroup(group);
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
}

// The planes of a camera and of a material cut a draw together up to one limit, which the draw checks.
TEST_F(Renderer3DTest, RefusesMoreClipPlanesThanADrawTakes) {
    const math::Plane3D distant{.normal = {1.0F, 0.0F, 0.0F}, .distance = -100.0F};
    camera.clipPlanes.assign(5, distant);
    Material3D::Options options;
    options.clipPlanes.assign(3, distant);
    Material3D material = Material3D::create(options);
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, material));
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    options.clipPlanes.push_back(distant);
    material.setOptions(options);
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_EQ(std::string(fixture.engine().getError()->what()), "At most 8 clip planes cut a surface, and its camera gives 5, its clip groups 0 and its material 4. Take planes away from one of them.");
}

// Copies of one mesh and material share a draw while the same planes cut them, so each clip group that crosses its instances draws them apart, also in the shadows that it cuts, while a group that keeps its instances whole and one that cuts them away cost nothing.
TEST_F(Renderer3DTest, DrawsTheInstancesOfEachClipGroupApart) {
    const Material3D material = Material3D::create();
    const math::Plane3D crossing{.normal = {0.0F, 1.0F, 0.0F}};
    const ClipGroup3D first = world->addClipGroup({.planes = {crossing}, .shadows = true});
    const ClipGroup3D second = world->addClipGroup({.planes = {crossing}});
    for (const ClipGroup3D group : {first, second, ClipGroup3D{}}) {
        for (const float x : {-1.0F, 1.0F}) {
            world->joinClipGroup(addAt({x, 0.0F, 0.0F}, material), group);
        }
    }

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 0.0F, 5.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 20.0F, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 6U);
    EXPECT_EQ(getRenderer().getStats().shadowCasters, 6U);

    // The shadow of the first frame stays in the atlas, so the frames after it count the draws of the view alone.
    fixture.frames(1);
    const Renderer3D::Stats apart = getRenderer().getStats();

    world->setClipGroup(second, {.planes = {{.normal = {0.0F, 1.0F, 0.0F}, .distance = -50.0F}}});
    fixture.frames(1);
    const Renderer3D::Stats whole = getRenderer().getStats();
    EXPECT_EQ(whole.instances, 6U);
    EXPECT_EQ(whole.drawCalls + 1U, apart.drawCalls);

    world->setClipGroup(first, {.planes = {{.normal = {0.0F, 1.0F, 0.0F}, .distance = 50.0F}}, .shadows = true});
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 4U);
    EXPECT_EQ(getRenderer().getStats().shadowCasters, 4U);

    world->removeClipGroup(first);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 6U);
}

// The planes of a material leave its shadows whole unless it clips them too, and those of a camera never cut a shadow.
TEST_F(Renderer3DTest, ClipsTheShadowsOfAMaterialOnlyWhenItAsksForIt) {
    const math::Plane3D right{.normal = {1.0F, 0.0F, 0.0F}};
    Material3D::Options options;
    options.clipPlanes = {right};
    Material3D material = Material3D::create(options);
    static_cast<void>(addAt({-2.0F, 0.0F, 0.0F}, material));
    static_cast<void>(addAt({2.0F, 0.0F, 0.0F}, material));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 0.0F, 5.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 20.0F, .castsShadows = true}));
    camera.clipPlanes = {right};
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowCasters, 2U);

    options.clipShadows = true;
    material.setOptions(options);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowCasters, 1U);
}

// An instance that no sphere of the world holds draws wherever it lies, and the parts of a world place their instances before the views of the frame cull them.
TEST_F(Renderer3DTest, DrawsWhatTheWorldCannotBound) {
    const MeshInstance3D behind = addAt({0.0F, 0.0F, 20.0F}, Material3D::create());
    world->setCulled(behind, false);
    const graphics::Texture picture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4));
    world->addPart(fixture.engine().getService<Graphics3DPlugin>().createSprite({.texture = picture}));
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 2U);
    EXPECT_EQ(getRenderer().getStats().culled, 0U);

    world->setCulled(behind, true);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);
    EXPECT_EQ(getRenderer().getStats().culled, 1U);
}

// Vertices that leave the bounds of a mesh bring new ones through `setBounds`, which every instance that already stands in the world takes, a batch too, so none of them vanishes at the edge of the view.
TEST_F(Renderer3DTest, DrawsAnInstanceWhoseMeshGrowsIntoTheView) {
    Mesh3D grown = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}), {.dynamic = true});
    const Material3D material = Material3D::create();
    static_cast<void>(world->add({.mesh = grown, .materials = {material}, .transform = placedAt({0.0F, 0.0F, 20.0F})}));
    const MeshInstance3D batched = world->add({.mesh = grown, .materials = {material}});
    world->setBatch(batched, std::array{placedAt({0.0F, 0.0F, 20.0F}), placedAt({1.0F, 0.0F, 20.0F})});
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().culled, 2U);

    grown.setBounds({{-1.0F, -1.0F, -30.0F}, {1.0F, 1.0F, 1.0F}});
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().culled, 0U);
}

// A viewport that reaches past the screen keeps the view of its whole part and draws what lies on the screen, and a view wholly off the screen draws nothing.
TEST_F(Renderer3DTest, DrawsThePartOfAViewportOnTheScreen) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    camera.viewport = {-0.5F, 0.25F, 1.0F, 1.0F};
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().views, 1U);
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1);

    camera.viewport = {1.25F, 0.0F, 0.5F, 1.0F};
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().views, 0U);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 1U);
}

// Two views that split a capture of an odd width in halves each cover whole pixels and meet at one edge, so no column between them stays without either view.
TEST_F(Renderer3DTest, PlacesViewsThatShareAnEdgeOnWholePixels) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(65, 32);
    Camera3D left = camera;
    left.viewport = {0.0F, 0.0F, 0.5F, 1.0F};
    Camera3D right = camera;
    right.viewport = {0.5F, 0.0F, 0.5F, 1.0F};
    // clang-format off
    drawEachFrame([&](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        getRenderer().render(world, left);
        getRenderer().render(world, right);
        engine.getFrameComposer().endCapture();
    });
    // clang-format on
    getGpu().setRecordingDraws(true);
    fixture.frames(1);

    std::vector<math::Rect2D> scissors;
    for (const gpu::NullDevice::DrawRecord& record : getGpu().getLastDraws()) {
        EXPECT_EQ(record.scissor.x, std::round(record.scissor.x));
        EXPECT_EQ(record.scissor.getRight(), std::round(record.scissor.getRight()));
        scissors.push_back(record.scissor);
    }

    EXPECT_NE(std::ranges::find(scissors, math::Rect2D{0.0F, 0.0F, 33.0F, 32.0F}), scissors.end());
    EXPECT_NE(std::ranges::find(scissors, math::Rect2D{33.0F, 0.0F, 32.0F, 32.0F}), scissors.end());
}

// A thousand triangles of two materials added in shuffled order draw with one change of pipeline for each material, since opaque and masked surfaces sort by pipeline first, and the triangles of each material draw in one instanced draw.
TEST_F(Renderer3DTest, SortsShuffledDrawsSoEachPipelineAppliesOnce) {
    const Material3D opaque = Material3D::create();
    const Material3D masked = Material3D::create({.alphaMode = Material3D::AlphaMode::Mask});
    std::vector<int> order(1000);
    std::iota(order.begin(), order.end(), 0);
    std::ranges::shuffle(order, std::mt19937(7));
    for (const int index : order) {
        const float x = static_cast<float>(index % 40) * 0.1F - 2.0F;
        const float y = static_cast<float>(index / 40) * 0.1F - 1.25F;
        static_cast<void>(addAt({x, y, -static_cast<float>(index % 7)}, index % 2 == 0 ? opaque : masked));
    }

    renderWorldEachFrame();
    fixture.frames(1);

    const Renderer3D::Stats& stats = getRenderer().getStats();
    EXPECT_EQ(stats.instances, 1000U);
    EXPECT_EQ(stats.pipelineChanges, 2U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].instances, 1000);
}

// The antialiasing of a camera runs on the resolved light of its view with the G-buffer it asks for and the jitter of the frame and of the frame before, whose history ends with a cut of the camera, and a camera that names an antialiasing that nobody added cannot draw.
TEST_F(Renderer3DTest, SmoothsTheLightOfAViewWithTheAntialiasingOfItsCamera) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto recording = std::make_shared<RecordingAntialiasing>();
    const core::Connection connection = getRenderer().addAntialiasing("recorded", recording);
    EXPECT_THROW(static_cast<void>(getRenderer().addAntialiasing("recorded", recording)), std::invalid_argument);
    camera.antialiasing = "recorded";
    renderWorldEachFrame();
    fixture.frames(2);

    // The G-buffer, the view of one sample, which an antialiasing with a jitter takes by default, and the image on the screen.
    EXPECT_EQ(recording->runs, 2);
    EXPECT_TRUE(recording->images);
    EXPECT_TRUE(recording->history);
    EXPECT_EQ(recording->previousJitter, -recording->jitter);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 3U);

    camera.cut();
    fixture.frames(1);
    EXPECT_FALSE(recording->history);
    EXPECT_EQ(recording->previousJitter, recording->jitter);
    fixture.frames(1);
    EXPECT_TRUE(recording->history);

    // The built-in methods draw after the resolve of the samples of the view: fast approximate antialiasing one pass, subpixel morphological antialiasing three, for its edges, its weights and its blend, and temporal antialiasing one after a G-buffer for the motion it follows and a view of one sample.
    camera.antialiasing = "fxaa";
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 4U);
    camera.antialiasing = "smaa";
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 6U);
    camera.antialiasing = "temporal";
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 4U);

    camera.antialiasing = "missing";
    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(refusal, "No antialiasing of 3D views has the name \"missing\". Add the antialiasing with \"addAntialiasing\" before a camera names it.");
}

// The jitter of a view follows the count of the frames that its slot drew, so a view that starts after the engine drew frames without it, and a second view that starts frames after the first, each draw the sequence of jitter from its first frame, frame by frame.
TEST_F(Renderer3DTest, GivesEveryNewViewTheSameSequenceOfJitterFromItsFirstFrame) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto recording = std::make_shared<JitterRecording>();
    const core::Connection connection = getRenderer().addAntialiasing("recorded", recording);
    camera.antialiasing = "recorded";
    Camera3D second = camera;
    second.viewport = {0.0F, 0.0F, 0.5F, 0.5F};
    fixture.frames(4);

    int views = 1;
    // clang-format off
    drawEachFrame([&](core::Engine& engine) {
        Renderer3D& renderer = engine.getService<graphics3d::Renderer3D>();
        renderer.render(world, camera);
        if (views > 1) {
            renderer.render(world, second);
        }
    });
    // clang-format on
    fixture.frames(3);
    views = 2;
    fixture.frames(5);

    const std::vector<math::Vec2>& first = recording->jitters[0];
    const std::vector<math::Vec2>& later = recording->jitters[1];
    ASSERT_EQ(first.size(), 8U);
    ASSERT_EQ(later.size(), 5U);
    for (std::size_t frame = 0; frame < first.size(); ++frame) {
        EXPECT_EQ(first[frame], JitterRecording::getJitterOf(frame)) << "frame " << frame;
    }

    for (std::size_t frame = 0; frame < later.size(); ++frame) {
        EXPECT_EQ(later[frame], first[frame]) << "frame " << frame;
    }
}

// The lens flares of a view measure what the view sees of each light that asks for one in a pass of one draw for each light, draw the elements of the flares in a pass of their own, one draw for each element of each light, and add them to the light of the view in a third pass, while a view whose lights ask for no flare keeps its light as it is without a pass.
TEST_F(Renderer3DTest, DrawsTheLensFlaresOfTheLightsThatAskForThem) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.0F, -2.0F}});
    camera.post.effects = {{"lensFlares"}};
    renderWorldEachFrame();
    fixture.frames(1);
    const std::size_t without = getGpu().getLastFrame().passes.size();

    lighting3d::Light3D flaring = world->getLight(lamp);
    flaring.lensFlare = true;
    world->setLight(lamp, flaring);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), without + 3U);

    const auto elements = static_cast<int>(LensFlares3D::Options::defaultElements().size());
    EXPECT_EQ(std::ranges::count(getGpu().getLastFrame().passes, elements, &gpu::NullDevice::PassRecord::draws), 1);
}

// A camera at a resolution scale other than 1 draws its view at that scale of its area and filters the light into an image of the size of its area in one more pass, a scale of 1 draws without it, and a scale that takes the view past the largest image of the device or outside 0.25 to 4 is refused.
TEST_F(Renderer3DTest, DrawsTheViewAtTheResolutionScaleOfItsCameraAndFiltersItToItsArea) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    renderWorldEachFrame();
    fixture.frames(1);
    const std::size_t plain = getGpu().getLastFrame().passes.size();

    camera.resolutionScale = 2.0F;
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), plain + 1U);
    camera.resolutionScale = 0.5F;
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), plain + 1U);
    camera.resolutionScale = 1.0F;
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), plain);

    // The upscaling along edges takes a pass more for its sharpening, which also runs at the size of the area, and a view larger than its area averages down in one pass.
    camera.upscaling = Camera3D::Upscaling::Sharp;
    const std::array<std::tuple<float, float, std::size_t>, 4> cases{{{0.5F, 0.5F, 2U}, {0.5F, 0.0F, 1U}, {1.0F, 0.5F, 1U}, {2.0F, 0.5F, 1U}}};
    for (const auto& [scale, sharpness, passes] : cases) {
        camera.resolutionScale = scale;
        camera.sharpness = sharpness;
        fixture.frames(1);
        EXPECT_EQ(getGpu().getLastFrame().passes.size(), plain + passes) << scale << " " << sharpness;
    }

    camera.upscaling = Camera3D::Upscaling::Linear;
    const graphics::RenderTarget wide = fixture.engine().getGraphics().createRenderTarget(8192, 16);
    camera.resolutionScale = 4.0F;
    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(wide);
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
        engine.getFrameComposer().endCapture();
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(refusal, "A 3D view of 8192 by 16 pixels at the resolution scale 4 draws 32768 by 64 pixels, more than this device holds in an image, 16384 pixels on a side. Lower the resolution scale of the camera.");
    EXPECT_THROW(Camera3D::checkResolutionScale(5.0F), std::invalid_argument);
}

// The antialiasing of a camera with the upscaling `Temporal` takes the light of a view smaller than its area to the size of the area, where the effects of the lens then run, and keeps its history while the scale of the view changes, also up to the size of the area. A camera whose upscaling asks for more than its antialiasing gives cannot draw.
TEST_F(Renderer3DTest, DrawsTheViewsOfTheScreenAtTheScaleOfTheAdaptiveQuality) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto lens = std::make_shared<RecordingPostEffect>(PostEffect3D::Needs{}, true);
    const core::Connection glowing = getRenderer().addPostEffect("recordedLens", lens);
    camera.post.effects = {{"recordedLens"}};
    renderWorldEachFrame();
    fixture.frames(1);
    const std::pair<int, int> area = lens->size;

    getGpu().measureFrames(0.1);
    getRenderer().setQuality({.adaptive = Quality3D::Adaptive{.budget = 0.010F, .minScale = 0.5F, .shadows = false, .probes = false}});
    fixture.frames(5);
    EXPECT_NEAR(lens->size.first, area.first / 2, 1);

    // The scale of the camera and the one of the frame multiply, while a fixed height and a camera that opts out keep the size that they ask for.
    camera.resolutionScale = 0.5F;
    fixture.frames(1);
    EXPECT_NEAR(lens->size.first, area.first / 4, 1);
    camera.renderHeight = 90;
    fixture.frames(1);
    EXPECT_EQ(lens->size.second, 90);
    camera.renderHeight.reset();
    camera.resolutionScale = 1.0F;
    camera.dynamicResolution = false;
    fixture.frames(1);
    EXPECT_EQ(lens->size, area);

    camera.dynamicResolution.reset();
    getRenderer().setQuality({});
    fixture.frames(1);
    EXPECT_EQ(lens->size, area);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// The tiles of a view shade at rates of their own once it holds the light of the frame before, and only its opaque surfaces take them, since a cut surface would lose blocks of its edges.
TEST_F(Renderer3DTest, ShadesTheOpaqueSurfacesOfAViewAtTheRatesOfItsTiles) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Mask})));
    // clang-format off
    const auto countRates = [this] {
        const std::vector<gpu::NullDevice::PassRecord>& passes = getGpu().getLastFrame().passes;
        std::pair<std::ptrdiff_t, int> counted{std::ranges::count_if(passes, &gpu::NullDevice::PassRecord::shadingRates), 0};
        for (const gpu::NullDevice::PassRecord& pass : passes) {
            counted.second += pass.coarseDraws;
        }

        return counted;
    };
    // clang-format on
    const std::pair<std::ptrdiff_t, int> whole{0, 0};
    const std::pair<std::ptrdiff_t, int> tiles{1, 1};
    renderWorldEachFrame();
    fixture.frames(2);
    EXPECT_EQ(countRates(), whole);

    camera.variableRateShading = true;
    fixture.frames(3);
    EXPECT_EQ(countRates(), tiles);
    camera.cut();
    fixture.frames(1);
    EXPECT_EQ(countRates(), whole);
    fixture.frames(1);
    EXPECT_EQ(countRates(), tiles);

    // Logarithmic depth writes the depth of each pixel in the fragment stage.
    camera.logarithmicDepth = true;
    fixture.frames(3);
    EXPECT_EQ(countRates().second, 0);
    camera.logarithmicDepth = false;
    camera.variableRateShading = false;
    fixture.frames(3);
    EXPECT_EQ(countRates(), whole);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

TEST_F(Renderer3DTest, GathersAViewOfAnyScaleAtTheSizeOfItsAreaThroughItsAntialiasing) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto recording = std::make_shared<RecordingAntialiasing>();
    const auto lens = std::make_shared<RecordingPostEffect>(PostEffect3D::Needs{}, true);
    const core::Connection smoothing = getRenderer().addAntialiasing("recorded", recording);
    const core::Connection glowing = getRenderer().addPostEffect("recordedLens", lens);
    camera.post.effects = {{"recordedLens"}};
    renderWorldEachFrame();
    fixture.frames(1);
    const std::pair<int, int> area = lens->size;

    recording->enlarges = true;
    camera.antialiasing = "recorded";
    camera.upscaling = Camera3D::Upscaling::Temporal;
    camera.resolutionScale = 0.5F;
    fixture.frames(2);
    EXPECT_NEAR(recording->size.first, area.first / 2, 1);
    EXPECT_EQ(recording->outputSize, area);
    EXPECT_NEAR(recording->enlarged, 2.0F, 0.02F);
    EXPECT_EQ(lens->size, area);
    EXPECT_EQ(lens->tile.width, area.first);

    for (const float scale : {0.75F, 1.0F, 0.5F}) {
        camera.resolutionScale = scale;
        fixture.frames(1);
        EXPECT_NEAR(recording->size.first, static_cast<float>(area.first) * scale, 1.0F);
        EXPECT_EQ(recording->outputSize, area) << scale;
        EXPECT_TRUE(recording->history) << scale;
        EXPECT_TRUE(lens->history) << scale;
    }

    // Without the upscaling the light keeps the size of the view, so a change of that size starts the history over.
    camera.upscaling = Camera3D::Upscaling::Linear;
    fixture.frames(1);
    EXPECT_EQ(recording->outputSize, recording->size);
    EXPECT_FALSE(recording->history);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();

    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    camera.upscaling = Camera3D::Upscaling::Temporal;
    camera.antialiasing = "fxaa";
    fixture.frames(1);
    EXPECT_EQ(refusal, "The antialiasing \"fxaa\" does not take a 3D view to the size of its area, which the upscaling \"temporal\" of its camera asks for. Name an antialiasing that does, such as \"temporal\", or another upscaling.");
    camera.antialiasing.clear();
    fixture.frames(1);
    EXPECT_EQ(refusal, "The upscaling \"temporal\" of a 3D camera gathers the samples of its antialiasing, and the camera names none. Set its \"antialiasing\" to \"temporal\", or name another upscaling.");
}

// The light shafts of a view draw, for each light that asks for them, the glow of the sky around it and three passes that spread it toward the light into a sum of every light, and add the sum to the light of the view in one more pass, while a view whose lights ask for no shafts keeps its light as it is without a pass.
TEST_F(Renderer3DTest, DrawsTheLightShaftsOfTheLightsThatAskForThem) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const LightInstance3D sun = world->addLight({.direction = {0.0F, -0.2F, 1.0F}});
    const LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {1.0F, 0.0F, -2.0F}});
    camera.post.effects = {{"lightShafts"}};
    renderWorldEachFrame();
    fixture.frames(1);
    const std::size_t without = getGpu().getLastFrame().passes.size();

    lighting3d::Light3D casting = world->getLight(sun);
    casting.lightShafts = true;
    world->setLight(sun, casting);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), without + 5U);

    casting = world->getLight(lamp);
    casting.lightShafts = true;
    world->setLight(lamp, casting);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), without + 9U);
}

// A view whose antialiasing stopped settling while the view holds still draws without jitter, so what reads its depth after the antialiasing holds as still as the image it kept, and the jitter turns again once something the view draws changes.
TEST_F(Renderer3DTest, DrawsWithoutJitterWhileTheAntialiasingKeepsItsImage) {
    Material3D material = Material3D::create();
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, material));
    const auto antialiasing = std::make_shared<RecordingAntialiasing>();
    antialiasing->keepsAfter = 3;
    const core::Connection connection = getRenderer().addAntialiasing("recording", antialiasing);
    camera.antialiasing = "recording";
    renderWorldEachFrame();
    fixture.frames(4);
    ASSERT_EQ(antialiasing->stillFrames, 3U);
    EXPECT_NE(antialiasing->jitter, math::Vec2{});

    fixture.frames(2);
    EXPECT_EQ(antialiasing->jitter, math::Vec2{});
    EXPECT_EQ(antialiasing->previousJitter, math::Vec2{});

    Material3D::Options options = material.getOptions();
    options.roughness = 0.9F;
    material.setOptions(options);
    fixture.frames(2);
    EXPECT_NE(antialiasing->jitter, math::Vec2{});
}

// A view counts as held still from the frame after its first and as settled in the frames after its antialiasing stopped gathering, so a tool that compares frames knows when the image stays, and it stops counting as either once something that it draws changes, which tells a view that moves from one that still gathers.
TEST_F(Renderer3DTest, CountsTheViewsThatSettled) {
    Material3D material = Material3D::create();
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, material));
    const auto antialiasing = std::make_shared<RecordingAntialiasing>();
    antialiasing->keepsAfter = 3;
    const core::Connection connection = getRenderer().addAntialiasing("recording", antialiasing);
    camera.antialiasing = "recording";
    renderWorldEachFrame();
    // clang-format off
    const auto count = [this](std::string_view name) {
        debug::Counters counters;
        fixture.engine().getFrameComposer().reportStats(counters);
        return counters.get(name);
    };
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(count("stillViews3D"), 0U);

    fixture.frames(3);
    ASSERT_EQ(antialiasing->stillFrames, 3U);
    EXPECT_EQ(getRenderer().getStats().views, 1U);
    EXPECT_EQ(count("stillViews3D"), 1U);
    EXPECT_EQ(count("settledViews3D"), 0U);

    fixture.frames(1);
    EXPECT_EQ(count("settledViews3D"), 1U);
    fixture.frames(1);
    EXPECT_EQ(count("settledViews3D"), 1U);

    Material3D::Options options = material.getOptions();
    options.roughness = 0.9F;
    material.setOptions(options);
    fixture.frames(1);
    EXPECT_EQ(count("stillViews3D"), 0U);
    EXPECT_EQ(count("settledViews3D"), 0U);
}

// A volume of fog whose puffs drift changes a view whose camera and surfaces hold still, and one without drifting puffs lets the view hold still.
TEST_F(Renderer3DTest, LetsGoOfAStillViewWhileThePuffsOfItsFogDrift) {
    static_cast<void>(addAt({}, Material3D::create()));
    lighting3d::FogVolume3D smoke{.noise = 1.0F};
    const FogVolumeInstance3D volume = world->addFogVolume(smoke);
    const core::Connection connection = getRenderer().addAntialiasing("recording", std::make_shared<RecordingAntialiasing>());
    camera.antialiasing = "recording";
    renderWorldEachFrame();
    fixture.frames(4);
    EXPECT_EQ(getRenderer().getStats().fogVolumes, 1U);
    EXPECT_EQ(getRenderer().getStats().stillViews, 1U);

    smoke.noiseVelocity = {0.0F, 1.0F, 0.0F};
    world->setFogVolume(volume, smoke);
    fixture.frames(3);
    EXPECT_EQ(getRenderer().getStats().stillViews, 0U);
}

// A camera under water that holds still sees the water change though no surface of the water stands in its view, so its antialiasing never holds on to the water of before.
TEST_F(Renderer3DTest, LetsGoOfAStillViewUnderWaterThatChanges) {
    Graphics3DPlugin& plugin = fixture.engine().getService<Graphics3DPlugin>();
    Material3D sea = Material3D::create({.shader = plugin.getShaders().getSurface("water")});
    const std::shared_ptr<Water3D> water = plugin.createWater({.material = sea, .time = 1.0});
    world->addPart(water);
    const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    static_cast<void>(world->add({.mesh = box, .materials = {sea}, .transform = math::Mat4::compose({0.0F, 0.0F, 10.0F}, math::Quat::identity(), {4.0F, 0.01F, 4.0F})}));
    static_cast<void>(addAt({0.0F, -5.0F, 0.0F}, Material3D::create()));
    camera.position = {0.0F, -5.0F, 10.0F};
    const core::Connection connection = getRenderer().addAntialiasing("recording", std::make_shared<RecordingAntialiasing>());
    camera.antialiasing = "recording";
    renderWorldEachFrame();
    // clang-format off
    const auto isStill = [this] {
        debug::Counters counters;
        fixture.frames(1);
        fixture.engine().getFrameComposer().reportStats(counters);
        return counters.get("stillViews3D") == 1U;
    };
    // clang-format on
    fixture.frames(3);
    ASSERT_TRUE(isStill());

    sea.set("water_color", std::array{0.5F, 0.1F, 0.1F, 1.0F});
    EXPECT_FALSE(isStill());
    EXPECT_TRUE(isStill());
    water->setLevel(0.5F);
    EXPECT_FALSE(isStill());
    EXPECT_TRUE(isStill());
    water->setUnderwater(false);
    EXPECT_FALSE(isStill());
}

// The device takes the pixels of the textures of a frame before its first pass, so the picture of the caustics draws after them and before the first view that reads it, once for all views of the world.
TEST_F(Renderer3DTest, DrawsTheCausticsOfAWaterBetweenTheTexturesAndTheViewsOfAFrame) {
    Graphics3DPlugin& plugin = fixture.engine().getService<Graphics3DPlugin>();
    const std::shared_ptr<Water3D> water = plugin.createWater({.material = Material3D::create({.shader = plugin.getShaders().getSurface("water")}), .time = 1.0, .caustics = true});
    ASSERT_EQ(water->getSupport(Water3D::Feature::Caustics).state, ViewEffect3D::Support::State::Supported);
    world->addPart(water);
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, 0.0F}}));
    static_cast<void>(addAt({0.0F, -5.0F, 0.0F}, Material3D::create()));
    // clang-format off
    drawEachFrame([this](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    });
    // clang-format on
    fixture.frames(2);

    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Texture painted = device.createDynamicTexture(1, 1, math::Color::white());
    fixture.frames(1);
    water->setTime(2.0);
    device.updateTexture(painted, std::array<std::uint8_t, 4>{255, 0, 0, 255});
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    std::vector<std::string> labels;
    std::ranges::transform(fixture.engine().getFrameComposer().getPasses(), std::back_inserter(labels), &graphics::FrameComposer::PassInfo::label);
    EXPECT_EQ(std::ranges::count(labels, "haylen-watercaustics3d-pass"), 1);
    EXPECT_LT(std::ranges::find(labels, "haylen-watercaustics3d-pass"), std::ranges::find(labels, "haylen-view3d-pass"));

    // Views that end above the water show no caustics, which draw again once a view reaches under the water.
    // clang-format off
    const auto drawsCaustics = [this, &water](double time) {
        water->setTime(time);
        fixture.frames(1);
        return std::ranges::any_of(fixture.engine().getFrameComposer().getPasses(), [](const graphics::FrameComposer::PassInfo& pass) { return pass.label == "haylen-watercaustics3d-pass"; });
    };
    // clang-format on
    camera.position = {0.0F, 5.0F, 0.0F};
    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi);
    EXPECT_FALSE(drawsCaustics(3.0));
    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kHalfPi);
    EXPECT_TRUE(drawsCaustics(4.0));
}

// An effect of the scene runs on the light of the view before its antialiasing, through the projection with the jitter of the frame, and an effect of the lens after it, through the projection without the jitter, whatever order the camera names them in.
TEST_F(Renderer3DTest, RunsTheEffectsOfTheSceneBeforeTheAntialiasing) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto antialiasing = std::make_shared<RecordingAntialiasing>();
    const auto lens = std::make_shared<RecordingPostEffect>(PostEffect3D::Needs{}, false);
    const auto scene = std::make_shared<RecordingPostEffect>(PostEffect3D::Needs{.depth = true}, true, PostEffect3D::Stage::Scene);
    const core::Connection antialiasingConnection = getRenderer().addAntialiasing("recording", antialiasing);
    const core::Connection lensConnection = getRenderer().addPostEffect("grading", lens);
    const core::Connection sceneConnection = getRenderer().addPostEffect("scene", scene);
    camera.antialiasing = "recording";
    camera.post.effects = {{"grading"}, {"scene"}};
    renderWorldEachFrame();
    fixture.frames(1);

    EXPECT_EQ(antialiasing->light, scene->output);
    EXPECT_EQ(lens->light, scene->output);
    EXPECT_NE(scene->light, scene->output);
    EXPECT_NE(scene->projection, lens->projection);

    // The jitter of the next frame moves the projection of the effect of the scene alone.
    const math::Mat4 sceneProjection = scene->projection;
    const math::Mat4 lensProjection = lens->projection;
    fixture.frames(1);
    EXPECT_NE(scene->projection, sceneProjection);
    EXPECT_EQ(lens->projection, lensProjection);
}

// The effects of the lens of a camera run in the order it names them, each on the light that the one before returned, under their names, with the G-buffer where one asks for it, and the built-in bloom draws its chain of passes, while a camera that names an effect that nobody added cannot draw.
TEST_F(Renderer3DTest, RunsTheEffectsOfTheLensThatTheCameraNamesInOrder) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto first = std::make_shared<RecordingPostEffect>(PostEffect3D::Needs{.depth = true}, true);
    const auto second = std::make_shared<RecordingPostEffect>(PostEffect3D::Needs{}, false);
    const core::Connection firstConnection = getRenderer().addPostEffect("first", first);
    const core::Connection secondConnection = getRenderer().addPostEffect("second", second);
    EXPECT_THROW(static_cast<void>(getRenderer().addPostEffect("bloom", first)), std::invalid_argument);
    camera.post.effects = {{"first"}, {"second"}};
    renderWorldEachFrame();
    fixture.frames(1);

    EXPECT_EQ(first->runs, 1);
    EXPECT_EQ(second->runs, 1);
    EXPECT_EQ(first->name, "first");
    EXPECT_EQ(second->name, "second");
    EXPECT_TRUE(first->gBuffer);
    EXPECT_EQ(second->light, first->output);
    EXPECT_NE(second->output, first->output);

    // The G-buffer, the view, its resolve and the image on the screen, and without the G-buffer once no effect reads it.
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 4U);
    camera.post.effects = {{"second"}};
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 3U);

    camera.post.effects = {{"bloom"}};
    fixture.frames(1);
    EXPECT_GT(getGpu().getLastFrame().passes.size(), 5U);

    camera.post.effects = {{"missing"}};
    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(refusal, "No effect of the lens of 3D views has the name \"missing\". Add the effect with \"addPostEffect\" before a camera names it.");
}

// An app keeps an effect named and moves its strength from 0. A view on the screen draws nothing for an effect that changes nothing, whatever stage it runs at and whatever it reads of the surfaces.
TEST_F(Renderer3DTest, DrawsNothingMoreForAnEffectThatChangesNothing) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    renderWorldEachFrame();
    // clang-format off
    const auto countPasses = [this] {
        fixture.frames(3);
        return getGpu().getLastFrame().passes.size();
    };
    // clang-format on
    const std::size_t plain = countPasses();

    struct Case {
        std::string name;
        PostSettings3D resting;
        PostSettings3D strong;
    };
    const std::vector<Case> cases{
        {"bloom", PostSettings3D::of(Bloom3D::Options{.intensity = 0.0F}), PostSettings3D::of(Bloom3D::Options{.intensity = 0.5F})}, {"depthOfField", PostSettings3D::of(DepthOfField3D::Options{.maxBlur = 0.0F}), PostSettings3D::of(DepthOfField3D::Options{})}, {"lens", PostSettings3D::of(Lens3D::Options{}), PostSettings3D::of(Lens3D::Options{.vignette = 0.5F})}, {"posterize", PostSettings3D::of(Posterize3D::Options{.strength = 0.0F}), PostSettings3D::of(Posterize3D::Options{})}, {"glitch", PostSettings3D::of(Glitch3D::Options{.strength = 0.0F}), PostSettings3D::of(Glitch3D::Options{})}, {"eyeDome", PostSettings3D::of(EyeDome3D::Options{.strength = 0.0F}), PostSettings3D::of(EyeDome3D::Options{})}, {"colorLook", PostSettings3D::of(ColorLook3D::Options{}), PostSettings3D::of(ColorLook3D::Options{.look = ColorLook3D::Look::Sepia})},
    };
    for (const Case& tested : cases) {
        camera.post.effects = {{.name = tested.name, .settings = tested.resting}};
        EXPECT_EQ(countPasses(), plain) << tested.name;
        camera.post.effects = {{.name = tested.name, .settings = tested.strong}};
        EXPECT_GT(countPasses(), plain) << tested.name;
    }

    camera.post.effects.clear();
    const auto occlusion = std::make_shared<AmbientOcclusion3D>(fixture.engine().getGraphics(), AmbientOcclusion3D::Options{.intensity = 0.0F});
    const core::Connection connection = getRenderer().addEffect("corners", occlusion);
    camera.effects = {"corners"};
    EXPECT_EQ(countPasses(), plain);
    occlusion->setOptions({.intensity = 1.0F});
    EXPECT_GT(countPasses(), plain);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Each camera gives an effect of its post chain settings of its own or none, which the effect takes in the views of that camera, the built-in bloom draws the levels of the settings of the camera in place of its own, and a camera whose settings the effect refuses cannot draw, with the name of the effect in the sentence.
TEST_F(Renderer3DTest, GivesEachEffectTheSettingsThatItsCameraNames) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto recording = std::make_shared<RecordingPostEffect>(PostEffect3D::Needs{}, false);
    const core::Connection connection = getRenderer().addPostEffect("recording", recording);
    const PostSettings3D strong = PostSettings3D::of(Bloom3D::Options{.intensity = 0.5F});
    camera.post.effects = {{.name = "recording", .settings = strong}};
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(recording->settings, strong);
    EXPECT_FLOAT_EQ(recording->settings.get<Bloom3D::Options>().intensity, 0.5F);

    camera.post.effects = {{"recording"}};
    fixture.frames(1);
    EXPECT_TRUE(recording->settings.empty());

    camera.post.effects = {{"bloom"}};
    fixture.frames(1);
    const std::size_t ownLevels = getGpu().getLastFrame().passes.size();
    camera.post.effects = {{.name = "bloom", .settings = PostSettings3D::of(Bloom3D::Options{.levels = 1})}};
    fixture.frames(1);
    EXPECT_LT(getGpu().getLastFrame().passes.size(), ownLevels);

    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    camera.post.effects = {{.name = "bloom", .settings = PostSettings3D::of(Lens3D::Options{})}};
    fixture.frames(1);
    EXPECT_EQ(refusal, "The camera gives the effect \"bloom\" settings that it refuses. The settings hold the options of another effect.");
    camera.post.effects = {{.name = "bloom", .settings = PostSettings3D::of(Bloom3D::Options{.intensity = -1.0F})}};
    fixture.frames(1);
    EXPECT_EQ(refusal, "The camera gives the effect \"bloom\" settings that it refuses. The intensity, the threshold and the dirt intensity of a bloom must be finite numbers of at least 0.");
}

// A view that clears to an image draws it in the sky queue, after its opaque and masked surfaces and before its blended ones, and a camera that clears to an image without one cannot draw.
TEST_F(Renderer3DTest, DrawsTheBackgroundImageBetweenMaskedAndBlendedSurfaces) {
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Mask})));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})));
    camera.clear = Camera3D::Clear::Image;
    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(refusal, "A camera that clears to an image needs a background image. Set the image of its background, or clear to a color.");

    refusal.clear();
    camera.clearColor.r = std::numeric_limits<float>::quiet_NaN();
    camera.background.image = fixture.engine().getGraphics().createTexture(4, 2, math::Color::white());
    fixture.frames(1);
    EXPECT_EQ(refusal, "The \"clearColor\" of a camera must be a color of finite numbers.");

    refusal.clear();
    camera.clearColor = math::Color::black();
    camera.background.image = fixture.engine().getGraphics().createTexture(4, 2, math::Color::white());
    fixture.frames(1);
    EXPECT_TRUE(refusal.empty());
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 4);
    EXPECT_EQ(getRenderer().getStats().pipelineChanges, 4U);

    // A view whose surfaces are all opaque draws its background after them.
    camera.clear = Camera3D::Clear::Color;
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 3);
}

// An environment bakes its cubes once for each change of its sky, in passes before the views of the frame, and the frame stays incomplete until the GPU hands back the ambient light of a sky that only the GPU knows. A camera that clears to the environment draws its background where no surface lies.
TEST_F(Renderer3DTest, BakesTheEnvironmentOnceAndDrawsItsBackground) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    camera.clear = Camera3D::Clear::Environment;
    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(refusal, "A 3D camera that clears to the environment needs an environment, of its own or of the world it draws. Give the camera or the world an environment, or clear to a color.");

    // A sky of 16 pixels draws its six faces, filters the two levels of its reflection cube and integrates its harmonics before the pass of the view.
    refusal.clear();
    const lighting3d::Environment3D environment = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Gradient, .resolution = 16});
    world->setEnvironment(environment);
    ASSERT_TRUE(fixture.frameUntil([this] { return std::ranges::any_of(getGpu().getLastFrame().passes, [](const gpu::NullDevice::PassRecord& pass) { return pass.label == "haylen-environment3d-pass"; }); }));
    EXPECT_TRUE(refusal.empty());
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 6U + 12U + 1U + 3U);
    EXPECT_TRUE(getRenderer().isBakingEnvironments());
    EXPECT_FALSE(fixture.engine().isFrameComplete());

    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isBakingEnvironments(); }));
    fixture.frames(1);
    EXPECT_TRUE(fixture.engine().isFrameComplete());
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 3U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);

    // A change of the intensity of the sky or of the reflection or of the rotation of the sky bakes nothing, and a change of the sky bakes the cubes again.
    lighting3d::Environment3D::Options options = environment.getOptions();
    options.intensity = 0.3F;
    options.reflectionIntensity = 0.5F;
    options.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), 1.0F);
    lighting3d::Environment3D shared = environment;
    shared.setOptions(options);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 3U);

    options.sky = lighting3d::Environment3D::Sky::Color;
    shared.setOptions(options);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 6U + 12U + 3U);
    EXPECT_FALSE(getRenderer().isBakingEnvironments());

    // The environment of the camera takes the place of the environment of its world.
    camera.environment = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Studio, .ambient = lighting3d::Environment3D::Ambient::Hemisphere, .resolution = 16});
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 6U + 12U + 3U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The programs of another kind of sky compile in the background. Until they are ready the view goes on with the sky and the light that it has, and no frame compiles one of them itself.
TEST_F(Renderer3DTest, KeepsTheSkyThatItHasUntilTheProgramsOfTheNextOneCompiled) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    camera.clear = Camera3D::Clear::Environment;
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Gradient, .resolution = 16}));
    drawEachFrame([this](core::Engine&) { getRenderer().render(world, camera); });
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && getRenderer().getStats().views == 1; }));
    fixture.frames(1);

    const auto countBakes = [this] { return std::ranges::count(getGpu().getLastFrame().passes, "haylen-environment3d-pass", &gpu::NullDevice::PassRecord::label); };
    getGpu().holdPipelines(true);
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16}));
    fixture.frames(4);
    EXPECT_EQ(countBakes(), 0);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2) << "The view lost its background while the programs of the next sky compiled.";

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([&countBakes] { return countBakes() > 0; }));
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete(); }));
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The materials that reflect one environment of their own share one bake of it, in passes before the views of the frame, while the world keeps none, and a change of the reflection intensity of that environment bakes nothing and sends the view only the lights block of the reflection.
TEST_F(Renderer3DTest, BakesTheReflectionEnvironmentOfMaterialsOnceForAllOfThem) {
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create()));
    renderWorldEachFrame();
    fixture.frames(2);
    const std::size_t plain = getGpu().getLastFrame().passes.size();

    // A sky of one color of 16 pixels draws its six faces and filters the two levels of its reflection cube once for both materials.
    lighting3d::Environment3D studio = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .resolution = 16});
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.reflectionEnvironment = studio})));
    const MeshInstance3D last = addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.reflectionEnvironment = studio}));
    std::ptrdiff_t bakes = 0;
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([&] {
        bakes += std::ranges::count(getGpu().getLastFrame().passes, "haylen-environment3d-pass", &gpu::NullDevice::PassRecord::label);
        return getGpu().getLastFrame().passes.size() == plain && !world->isAwaitingPipelines(last) && bakes > 0;
    }));
    // clang-format on
    EXPECT_EQ(bakes, 6 + 12);
    EXPECT_EQ(getRenderer().getStats().instances, 3U);
    const int stillWrites = getGpu().getLastFrame().bufferWrites;

    lighting3d::Environment3D::Options options = studio.getOptions();
    options.reflectionIntensity = 0.5F;
    studio.setOptions(options);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), plain);
    EXPECT_EQ(getGpu().getLastFrame().bufferWrites, stillWrites + 1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The depth prepass draws the opaque surfaces of a view before the view lights them, and surfaces of the overlay queue stay out of the G-buffer of the effects and out of the shadows.
TEST_F(Renderer3DTest, DrawsTheDepthOfOpaqueSurfacesFirstAndKeepsOverlaysOutOfTheGBuffer) {
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Mask})));
    static_cast<void>(addAt({0.0F, 1.0F, 0.0F}, Material3D::create({.overlay = true})));
    camera.depthPrepass = true;
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 6);

    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red});
    const core::Connection connection = getRenderer().addEffect("recorded", effect);
    camera.effects = {"recorded"};
    camera.depthPrepass = false;
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 0.0F, 6.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 20.0F, .castsShadows = true}));
    fixture.frames(1);

    // The tile of the spot light clears and draws the three surfaces that are not overlays, the G-buffer the same three, and the view all four.
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_GE(frame.passes.size(), 3U);
    EXPECT_EQ(frame.passes[0].draws, 4);
    EXPECT_EQ(frame.passes[1].draws, 3);
    EXPECT_EQ(frame.passes[2].draws, 4);
}

// The data of every instance and the lights of the view reach the GPU in the first frame, and later frames send only the instances that changed. The ten instances share their mesh and material, so the view draws them in one draw, whose stream on the modern tier holds the index of each record in the storage buffer of the world, 4 bytes each, and takes nothing more while the draws keep their instances.
TEST_F(Renderer3DTest, SendsOnlyTheInstancesThatChanged) {
    ASSERT_EQ(getRenderer().getTier(), Tier3D::Modern);
    const Material3D material = Material3D::create();
    std::vector<MeshInstance3D> instances;
    for (int index = 0; index < 10; ++index) {
        instances.push_back(addAt({static_cast<float>(index) * 0.2F - 1.0F, 0.0F, 0.0F}, material));
    }

    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, 10 * Renderer3D::kInstanceRecordSize + 10 * sizeof(std::uint32_t) + Renderer3D::kLightsBlockSize);

    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, 0U);

    world->setTransform(instances[2], placedAt({0.0F, 1.0F, 0.0F}));
    world->setTint(instances[5], math::Color::black());
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, 2 * Renderer3D::kInstanceRecordSize);
    EXPECT_TRUE(world->getChanged().empty());

    // The instance that moved takes its own matrix as that of the frame before in the next frame, so it shows no motion while it holds still.
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, Renderer3D::kInstanceRecordSize);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, 0U);
}

// The custom data of an instance reaches its record, which a change of it sends again, and numbers that are not finite never reach it.
TEST_F(Renderer3DTest, WritesTheCustomDataOfEachInstanceIntoItsRecord) {
    const Material3D material = Material3D::create();
    const MeshInstance3D first = addAt({-0.5F, 0.0F, 0.0F}, material);
    const MeshInstance3D second = addAt({0.5F, 0.0F, 0.0F}, material);
    world->setCustomData(second, {1.0F, 2.0F, 3.0F, 4.0F});
    getGpu().setRecordingWrites(true);
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRecordFloats(2, kCustomDataFloat), (std::vector<float>{0.0F, 1.0F}));
    EXPECT_EQ(getRecordFloats(2, kCustomDataFloat + 3), (std::vector<float>{0.0F, 4.0F}));

    world->setCustomData(first, {5.0F, 0.0F, 0.0F, 0.0F});
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, Renderer3D::kInstanceRecordSize);
    EXPECT_EQ(world->getCustomData(first), (math::Vec4{5.0F, 0.0F, 0.0F, 0.0F}));
    EXPECT_THROW(world->setCustomData(first, {std::nanf(""), 0.0F, 0.0F, 0.0F}), std::invalid_argument);
}

// Instances that change apart from each other reach the GPU in a bounded number of writes, which take the records between them along, since every write costs the GPU a copy of its own, so the records from the first to the last that changed reach it.
TEST_F(Renderer3DTest, SendsScatteredChangesInFewWrites) {
    const Material3D material = Material3D::create();
    std::vector<MeshInstance3D> instances;
    for (int index = 0; index < 1000; ++index) {
        instances.push_back(addAt({static_cast<float>(index % 40) * 0.05F - 1.0F, static_cast<float>(index / 40) * 0.05F - 0.6F, 0.0F}, material));
    }

    renderWorldEachFrame();
    fixture.frames(2);
    for (std::size_t index = 0; index < instances.size(); index += 2) {
        world->setTint(instances[index], math::Color::black());
    }

    fixture.frames(1);
    EXPECT_LE(getGpu().getLastFrame().bufferWrites, 40);
    EXPECT_GE(getRenderer().getStats().uploadedBytes, 999 * Renderer3D::kInstanceRecordSize);
}

// A batch hands the GPU the copies that changed alone: none for the copies that it already holds, and the one that moved, in the frame of its move and in the frame after it, which takes the matrix of the frame before along.
TEST_F(Renderer3DTest, SendsTheCopiesOfABatchThatChangedAlone) {
    std::vector<math::Mat4> copies;
    for (int index = 0; index < 100; ++index) {
        copies.push_back(placedAt({static_cast<float>(index % 10) * 0.2F - 1.0F, static_cast<float>(index / 10) * 0.2F - 1.0F, 0.0F}));
    }

    const MeshInstance3D batch = addAt({0.0F, 0.0F, 0.0F}, Material3D::create());
    world->setBatch(batch, copies);
    renderWorldEachFrame();
    fixture.frames(3);
    ASSERT_EQ(getRenderer().getStats().uploadedBytes, 0U);

    world->setBatch(batch, copies);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, Renderer3D::kInstanceRecordSize) << "The record of the instance alone.";

    copies[50] = placedAt({0.05F, 0.0F, 0.0F});
    world->setBatch(batch, copies);
    for (int frame = 0; frame < 2; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(getRenderer().getStats().uploadedBytes, 2 * Renderer3D::kInstanceRecordSize) << frame;
    }

    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, 0U);
}

// The record of an instance holds its world matrix of the frame before, which a move leaves behind for one frame, and an instance new to a place, such as the last one that a removal moves into it, starts without motion.
TEST_F(Renderer3DTest, KeepsTheMatrixOfTheFrameBeforeOfEachInstance) {
    const Material3D material = Material3D::create();
    const MeshInstance3D first = addAt({-1.0F, 0.0F, 0.0F}, material);
    const MeshInstance3D last = addAt({1.0F, 0.0F, 0.0F}, material);
    renderWorldEachFrame();
    fixture.frames(1);
    getGpu().setRecordingWrites(true);

    // clang-format off
    const auto findRecord = [&]() -> std::optional<std::array<float, 28>> {
        for (const gpu::NullDevice::WrittenBuffer& write : getGpu().getLastBufferWrites()) {
            if (write.bytes.size() == Renderer3D::kInstanceRecordSize && write.offset == 0) {
                std::array<float, 28> values{};
                std::memcpy(values.data(), write.bytes.data(), sizeof(values));
                return values;
            }
        }
        return std::nullopt;
    };
    // clang-format on
    world->setTransform(first, placedAt({-1.0F, 2.0F, 0.0F}));
    fixture.frames(1);
    std::optional<std::array<float, 28>> record = findRecord();
    ASSERT_TRUE(record);
    EXPECT_FLOAT_EQ((*record)[7], 2.0F);
    EXPECT_FLOAT_EQ((*record)[23], 0.0F);

    fixture.frames(1);
    record = findRecord();
    ASSERT_TRUE(record);
    EXPECT_FLOAT_EQ((*record)[23], 2.0F);

    world->remove(first);
    fixture.frames(1);
    record = findRecord();
    ASSERT_TRUE(record);
    EXPECT_FLOAT_EQ((*record)[3], 1.0F);
    EXPECT_FLOAT_EQ((*record)[19], 1.0F);
    EXPECT_TRUE(world->contains(last));
}

// A batch that moves in every frame shows the motion of each frame, as one whose copies move does, and none once it holds still.
TEST_F(Renderer3DTest, KeepsTheMatrixOfTheFrameBeforeOfABatchThatMovesInEveryFrame) {
    const MeshInstance3D row = addAt({0.0F, 0.0F, 0.0F}, Material3D::create());
    world->setBatch(row, std::vector{placedAt({-1.0F, 0.0F, 0.0F}), placedAt({0.0F, 0.0F, 0.0F}), placedAt({1.0F, 0.0F, 0.0F})});
    renderWorldEachFrame();
    fixture.frames(1);
    getGpu().setRecordingWrites(true);
    for (const float height : {1.0F, 2.0F, 3.0F}) {
        world->setTransform(row, placedAt({0.0F, height, 0.0F}));
        fixture.frames(1);
        EXPECT_EQ(getRecordFloats(3, 7), std::vector<float>(3, height));
        EXPECT_EQ(getRecordFloats(3, 23), std::vector<float>(3, height - 1.0F));
    }

    fixture.frames(1);
    EXPECT_EQ(getRecordFloats(3, 23), std::vector<float>(3, 3.0F));
}

// A compute program writes the copies, so the batch draws the count it names from the buffer of the app in one draw, inside the box it names, and the CPU writes no record.
TEST_F(Renderer3DTest, DrawsTheCopiesThatAComputeProgramWrites) {
    const MeshInstance3D swarm = addAt({40.0F, 0.0F, 0.0F}, Material3D::create());
    const graphics::Buffer records = fixture.engine().getGraphics().createBuffer(500 * WrittenCopies3D::kRecordSize, {.usage = {.vertex = true, .storage = true}, .update = graphics::Buffer::Update::Dynamic});
    world->setBatch(swarm, {.records = records, .count = 500, .bounds = {{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}});
    renderWorldEachFrame();
    getGpu().setRecordingDraws(true);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);
    ASSERT_FALSE(getGpu().getLastDraws().empty());
    EXPECT_EQ(getGpu().getLastDraws().front().instances, 500);

    world->setBatch(swarm, {.records = records, .count = 500, .bounds = {{399.0F, -1.0F, -1.0F}, {401.0F, 1.0F, 1.0F}}});
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 0U);

    EXPECT_THROW(world->setBatch(swarm, {.records = records, .count = 501, .bounds = {{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}}), std::invalid_argument);
    world->clearBatch(swarm);
    world->setTransform(swarm, math::Mat4::identity());
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);
}

// A view takes the lights that reach what it sees, at most its limit, and counts those it cuts, while a light out of sight or hidden is no light of the view.
TEST_F(Renderer3DTest, TakesTheLightsThatReachTheViewUpToItsLimit) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional}));
    const int points = static_cast<int>(getRenderer().getLightBudget()) + 12;
    for (int index = 0; index < points; ++index) {
        const float angle = static_cast<float>(index) * 0.1F;
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = static_cast<float>(index + 1), .position = {std::cos(angle) * 1.5F, std::sin(angle) * 1.5F, 0.0F}, .range = 2.0F}));
    }

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 0.0F, 40.0F}, .range = 5.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .visible = false}));
    renderWorldEachFrame();
    fixture.frames(1);

    const Renderer3D::Stats& stats = getRenderer().getStats();
    EXPECT_EQ(stats.lights, getRenderer().getLightBudget());
    EXPECT_EQ(stats.lightsCut, 13U);

    debug::Counters counters;
    fixture.engine().getFrameComposer().reportStats(counters);
    EXPECT_EQ(counters.get("lights3D"), getRenderer().getLightBudget());
    EXPECT_EQ(counters.get("lightsCut3D"), 13U);

    Quality3D quality = getRenderer().getQuality();
    quality.lights = 16;
    getRenderer().setQuality(quality);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().lights, 16U);
}

// A view draws the decals that it sees, those that cover the most of it once there are more than it holds, and counts the ones it leaves out, while a decal that is hidden, sees no layer, covers nothing, lies out of sight or past its distance is no decal of the view.
TEST_F(Renderer3DTest, DrawsTheDecalsThatItSeesUpToItsLimit) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    for (std::size_t index = 0; index < RenderWorld3D::kMaxViewDecals + 3; ++index) {
        static_cast<void>(world->addDecal({.position = {static_cast<float>(index) * 0.001F, 0.0F, 0.0F}}));
    }

    static_cast<void>(world->addDecal({.visible = false}));
    static_cast<void>(world->addDecal({.layers = 0}));
    static_cast<void>(world->addDecal({.color = {.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 0.0F}}));
    static_cast<void>(world->addDecal({.position = {0.0F, 0.0F, 40.0F}}));
    static_cast<void>(world->addDecal({.maxDistance = 5.0F}));
    renderWorldEachFrame();
    fixture.frames(1);

    const Renderer3D::Stats& stats = getRenderer().getStats();
    EXPECT_EQ(stats.decals, RenderWorld3D::kMaxViewDecals);
    EXPECT_EQ(stats.decalsCut, 3U);

    debug::Counters counters;
    fixture.engine().getFrameComposer().reportStats(counters);
    EXPECT_EQ(counters.get("decals3D"), RenderWorld3D::kMaxViewDecals);
    EXPECT_EQ(counters.get("decalsCut3D"), 3U);
}

// Instances of one mesh and one material share a draw unless the layers of a decal of the view tell them apart.
TEST_F(Renderer3DTest, SplitsADrawOnlyWhereADecalTellsItsInstancesApart) {
    const Material3D material = Material3D::create();
    const MeshInstance3D floor = addAt({-1.0F, 0.0F, 0.0F}, material);
    const MeshInstance3D figure = addAt({1.0F, 0.0F, 0.0F}, material);
    world->setLayers(floor, 1);
    world->setLayers(figure, 2);
    const DecalInstance3D decal = world->addDecal({});
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);

    world->setDecal(decal, {.layers = 1});
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);

    // Neither instance takes a decal of a layer that both lack, so they share a draw again.
    world->setDecal(decal, {.layers = 4});
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
}

// The textures of the decals copy into the layers of one texture array when a view first shows them and when their pixels change, once for a texture that several decals share, and for a render target once after each frame that draws into it.
TEST_F(Renderer3DTest, CopiesTheTexturesOfDecalsWhenTheyChange) {
    // clang-format off
    const auto countCopies = [this] {
        const std::vector<std::string> groups = getPassGroups();
        return std::ranges::count_if(groups, [](const std::string& group) { return group == "haylen-decals3d"; });
    };
    // clang-format on
    graphics::Device& graphics = fixture.engine().getGraphics();
    const graphics::Texture painted = graphics.createDynamicTexture(2, 2, math::Color::white());
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addDecal({.position = {-0.5F, 0.0F, 0.0F}, .baseColorTexture = painted}));
    static_cast<void>(world->addDecal({.position = {0.5F, 0.0F, 0.0F}, .baseColorTexture = painted}));
    const graphics::RenderTarget drawn = graphics.createRenderTarget(2, 2);
    bool drawsTarget = false;
    drawWithTarget(drawn, drawsTarget);
    fixture.frames(1);

    // Each mip level of a layer takes a pass of its own.
    constexpr int kLevels = std::bit_width(static_cast<unsigned int>(RenderSettings3D::kDefaultDecalTextureSize));
    EXPECT_EQ(countCopies(), kLevels);
    fixture.frames(1);
    EXPECT_EQ(countCopies(), 0);

    const std::vector<std::uint8_t> black(16, 0);
    graphics.updateTexture(painted, black);
    fixture.frames(1);
    EXPECT_EQ(countCopies(), kLevels);

    static_cast<void>(world->addDecal({.emissiveTexture = drawn.getTexture()}));
    fixture.frames(1);
    EXPECT_EQ(countCopies(), kLevels);
    fixture.frames(1);
    EXPECT_EQ(countCopies(), 0);

    drawsTarget = true;
    fixture.frames(1);
    drawsTarget = false;
    std::ptrdiff_t copies = countCopies();
    for (int frame = 0; frame < 3; ++frame) {
        fixture.frames(1);
        copies += countCopies();
    }

    EXPECT_EQ(copies, kLevels);
}

// The textures of the decals of a place give their layers to those of the next place at once, so two places with more textures than the array has layers never fail together, while one frame that needs more of them does.
TEST_F(Renderer3DTest, GivesTheLayersOfTheDecalsOfAnEarlierPlaceToTheNext) {
    constexpr int kPictures = DecalAtlas3D::kMaxLayers / 2 + 1;
    graphics::Device& graphics = fixture.engine().getGraphics();
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    std::vector<DecalInstance3D> decals;
    // clang-format off
    const auto addPlace = [&] {
        for (int picture = 0; picture < kPictures; ++picture) {
            decals.push_back(world->addDecal({.baseColorTexture = graphics.createDynamicTexture(1, 1, math::Color::white())}));
        }
    };
    // clang-format on
    renderWorldEachFrame();
    addPlace();
    fixture.frames(1);
    for (const DecalInstance3D decal : decals) {
        world->removeDecal(decal);
    }

    addPlace();
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    addPlace();
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
}

// The picture that a light shines through starts the still frames of a view over when its pixels change.
TEST_F(Renderer3DTest, StartsItsStillFramesOverWhenTheCookieOfALightChanges) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    graphics::Device& graphics = fixture.engine().getGraphics();
    const graphics::Texture painted = graphics.createDynamicTexture(2, 2, math::Color::white());
    static_cast<void>(addAt({}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .cookie = painted}));
    camera.effects = {"recording"};
    renderWorldEachFrame();
    fixture.frames(3);
    ASSERT_EQ(effect->stillFrames, 2U);

    const std::vector<std::uint8_t> black(16, 0);
    graphics.updateTexture(painted, black);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 1U);
}

// A decal that changes, a texture of one whose pixels change and a decal that leaves start the still frames of a view over.
TEST_F(Renderer3DTest, StartsItsStillFramesOverWhenADecalChanges) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    graphics::Device& graphics = fixture.engine().getGraphics();
    const graphics::Texture painted = graphics.createDynamicTexture(2, 2, math::Color::white());
    static_cast<void>(addAt({}, Material3D::create()));
    const DecalInstance3D decal = world->addDecal({.baseColorTexture = painted});
    camera.effects = {"recording"};
    renderWorldEachFrame();
    fixture.frames(3);
    ASSERT_EQ(effect->stillFrames, 2U);

    RenderWorld3D::DecalOptions options = world->getDecal(decal);
    options.color = math::Color::black();
    world->setDecal(decal, options);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 1U);

    const std::vector<std::uint8_t> black(16, 0);
    graphics.updateTexture(painted, black);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 1U);

    world->removeDecal(decal);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
}

// A reflection probe captures its six faces over as many frames as it asks for, which stay incomplete until its first light shows, and captures again after a refresh, once it moved or once its interval passed, as its update mode says, and never while no view sees it. Before the first complete frame of the app, a capture draws in one frame.
TEST_F(Renderer3DTest, CapturesAReflectionProbeWhenItsUpdateModeSays) {
    using Update = lighting3d::ReflectionProbe3D::Update;
    static_cast<void>(addAt({}, Material3D::create()));
    lighting3d::ReflectionProbe3D options{.size = {3.0F, 3.0F, 3.0F}, .resolution = 16, .update = Update::Once, .facesPerFrame = 2};
    const ReflectionProbeInstance3D probe = world->addReflectionProbe(options);
    renderWorldEachFrame();
    // clang-format off
    const auto countFaces = [this](int frames) {
        std::size_t faces = 0;
        for (int frame = 0; frame < frames; ++frame) {
            fixture.frames(1);
            const std::size_t drawn = getRenderer().getStats().reflectionProbeFaces;
            EXPECT_LE(drawn, 2U);
            faces += drawn;
        }

        return faces;
    };
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().reflectionProbes == 1; }));
    EXPECT_TRUE(getRenderer().isAwaitingProbes());
    EXPECT_FALSE(fixture.engine().isFrameComplete());
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isAwaitingProbes(); }));
    fixture.frames(1);
    EXPECT_TRUE(fixture.engine().isFrameComplete());
    EXPECT_FALSE(getRenderer().isCapturingProbes());

    // Another place, box or intensity changes nothing of what a probe that captures once shows.
    options.position = {0.5F, 0.0F, 0.0F};
    options.size = {4.0F, 4.0F, 4.0F};
    options.intensity = 0.5F;
    world->setReflectionProbe(probe, options);
    EXPECT_EQ(countFaces(10), 0U);
    world->refreshReflectionProbe(probe);
    EXPECT_EQ(countFaces(10), 6U);

    options.update = Update::Move;
    world->setReflectionProbe(probe, options);
    EXPECT_EQ(countFaces(10), 0U);
    options.position = {1.0F, 0.0F, 0.0F};
    world->setReflectionProbe(probe, options);
    EXPECT_EQ(countFaces(10), 6U);

    // Another sky and another sun start a capture each, and a lamp starts none.
    options.update = Update::Sky;
    world->setReflectionProbe(probe, options);
    static_cast<void>(countFaces(10));
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .resolution = 16}));
    EXPECT_EQ(countFaces(20), 6U);
    static_cast<void>(world->addLight({.intensity = 2.0F, .direction = {0.0F, -1.0F, 0.0F}}));
    EXPECT_EQ(countFaces(20), 6U);
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 1.0F, 0.0F}}));
    EXPECT_EQ(countFaces(20), 0U);

    // The interval of a second starts with the capture of the refresh, which draws in the first frames of the count.
    options.update = Update::Interval;
    options.updateInterval = 1.0F;
    world->setReflectionProbe(probe, options);
    world->refreshReflectionProbe(probe);
    static_cast<void>(countFaces(10));
    EXPECT_EQ(countFaces(30), 0U);
    EXPECT_EQ(countFaces(40), 6U);

    camera.lookAt({0.0F, 0.0F, 100.0F});
    fixture.frames(2);
    EXPECT_EQ(countFaces(90), 0U);
    EXPECT_FALSE(getRenderer().isCapturingProbes());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// An app that starts with probes in sight draws whole captures until its first complete frame, so the splash screen waits as little as it can.
TEST(Renderer3DStartTest, CapturesWholeReflectionProbesUntilTheFirstCompleteFrame) {
    test::EngineFixture opening;
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    const auto rooms = std::make_shared<RenderWorld3D>();
    static_cast<void>(rooms->add({.mesh = Mesh3D::create(opening.engine().getGraphics(), data), .materials = {Material3D::create()}}));
    const ReflectionProbeInstance3D first = rooms->addReflectionProbe({.resolution = 16});
    static_cast<void>(rooms->addReflectionProbe({.resolution = 16}));
    const Camera3D eye{.position = {0.0F, 0.0F, 10.0F}};
    // clang-format off
    opening.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&rooms, &eye](core::Engine& engine) {
        engine.getService<Renderer3D>().render(rooms, eye);
    }));
    // clang-format on
    const auto& renderer = opening.engine().getService<Renderer3D>();
    std::size_t most = 0;
    // clang-format off
    ASSERT_TRUE(opening.frameUntil([&] {
        most = std::max(most, renderer.getStats().reflectionProbeFaces);
        return opening.engine().isFrameComplete();
    }));
    // clang-format on
    EXPECT_EQ(most, 6U);
    EXPECT_FALSE(renderer.isAwaitingProbes());

    rooms->refreshReflectionProbe(first);
    opening.frames(2);
    EXPECT_EQ(renderer.getStats().reflectionProbeFaces, 1U);
    EXPECT_EQ(opening.engine().getError(), nullptr);
}

// The new light of a probe starts the still frames of a view over once it lands, so what a view gathered over its frames never keeps the old one.
TEST_F(Renderer3DTest, StartsItsStillFramesOverWhenTheLightOfAProbeLands) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    static_cast<void>(addAt({}, Material3D::create()));
    const ReflectionProbeInstance3D probe = world->addReflectionProbe({.resolution = 16, .facesPerFrame = 6});
    camera.effects = {"recording"};
    renderWorldEachFrame();
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().reflectionProbes == 1 && !getRenderer().isAwaitingProbes(); }));
    fixture.frames(4);
    const std::uint64_t still = effect->stillFrames;
    ASSERT_GE(still, 3U);

    // The faces draw after the views of a frame, and the light lands in the next one.
    world->refreshReflectionProbe(probe);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, still + 1);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, still + 2);
    EXPECT_EQ(getRenderer().getStats().reflectionProbeFaces, 6U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
}

// A view takes at most the reflection probes that its programs hold, those that cover the most of it, and counts the ones it leaves out, and a probe with an environment of its own lights without a capture, as soon as the programs of its sky compiled.
TEST_F(Renderer3DTest, TakesTheReflectionProbesThatItSeesUpToItsLimit) {
    static_cast<void>(addAt({}, Material3D::create()));
    const lighting3d::Environment3D sky = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .resolution = 16});
    for (std::size_t index = 0; index < RenderWorld3D::kMaxViewReflectionProbes + 3; ++index) {
        static_cast<void>(world->addReflectionProbe({.position = {static_cast<float>(index) * 0.001F, 0.0F, 0.0F}, .environment = sky}));
    }

    static_cast<void>(world->addReflectionProbe({.visible = false}));
    static_cast<void>(world->addReflectionProbe({.layers = 0}));
    renderWorldEachFrame();
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().views == 1 && !getRenderer().isAwaitingProbes(); }));
    fixture.frames(1);
    const Renderer3D::Stats& stats = getRenderer().getStats();
    EXPECT_EQ(stats.reflectionProbes, RenderWorld3D::kMaxViewReflectionProbes);
    EXPECT_EQ(stats.reflectionProbesCut, 3U);
    EXPECT_EQ(stats.reflectionProbeFaces, 0U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A grid of light probes captures its probes over as many frames as it asks for, once for each of its bounces, which stay incomplete until its first light shows, and captures again after a refresh and once its interval passed, then over the grid once. A grid that holds baked probes lights at once and never draws a face, and one whose probes the app takes back captures the world.
TEST_F(Renderer3DTest, CapturesAGridOfLightProbesWhenItsUpdateModeSays) {
    using Update = lighting3d::LightProbeGrid3D::Update;
    constexpr std::size_t kPass = 8 * 6;
    static_cast<void>(addAt({}, Material3D::create()));
    lighting3d::LightProbeGrid3D options{.size = {3.0F, 3.0F, 3.0F}, .counts = {2, 2, 2}, .resolution = 8, .probesPerFrame = 2, .bounces = 3};
    const LightProbeGridInstance3D grid = world->addLightProbeGrid(options);
    renderWorldEachFrame();
    // clang-format off
    const auto countFaces = [this](int frames) {
        std::size_t faces = 0;
        for (int frame = 0; frame < frames; ++frame) {
            fixture.frames(1);
            const std::size_t drawn = getRenderer().getStats().lightProbeFaces;
            EXPECT_LE(drawn, 12U);
            faces += drawn;
        }

        return faces;
    };
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().lightProbeGrids == 1; }));
    EXPECT_TRUE(getRenderer().isAwaitingProbes());
    EXPECT_FALSE(fixture.engine().isFrameComplete());
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isAwaitingProbes(); }));
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturingProbes(); }));
    EXPECT_TRUE(fixture.engine().isFrameComplete());

    options.intensity = 0.5F;
    options.priority = 1;
    world->setLightProbeGrid(grid, options);
    EXPECT_EQ(countFaces(20), 0U);
    world->refreshLightProbeGrid(grid);
    EXPECT_EQ(countFaces(20), 3 * kPass);

    // The interval of a second starts with the capture of the refresh, which draws in the first frames of the count.
    options.update = Update::Interval;
    options.updateInterval = 1.0F;
    world->setLightProbeGrid(grid, options);
    world->refreshLightProbeGrid(grid);
    EXPECT_EQ(countFaces(20), 3 * kPass);
    EXPECT_EQ(countFaces(30), 0U);
    EXPECT_EQ(countFaces(30), kPass);

    options.update = Update::Once;
    options.probes = lighting3d::LightProbes3D({.harmonics = std::vector<lighting3d::LightHarmonics3D>(8)});
    world->setLightProbeGrid(grid, options);
    world->refreshLightProbeGrid(grid);
    EXPECT_EQ(countFaces(20), 0U);
    EXPECT_FALSE(getRenderer().isAwaitingProbes());
    options.probes.reset();
    world->setLightProbeGrid(grid, options);
    EXPECT_EQ(countFaces(20), 3 * kPass);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A screen may leave at any moment of the capture of its grid, also once a frame without a view planned the last light of it, and its world may go then or much later. The world of the next screen draws as if the one before had never been there.
TEST_F(Renderer3DTest, DrawsTheNextWorldWheneverTheOneBeforeLeavesItsCapture) {
    constexpr int kMostFrames = 16;
    renderWorldEachFrame();
    for (int frames = 0; frames < kMostFrames; ++frames) {
        for (const int hidden : {0, 2, 200}) {
            SCOPED_TRACE(std::format("The world leaves after {} frames, hidden for {} more.", frames, hidden));
            world = std::make_shared<RenderWorld3D>();
            static_cast<void>(addAt({}, Material3D::create()));
            static_cast<void>(world->addLightProbeGrid({.size = {3.0F, 3.0F, 3.0F}, .counts = {2, 2, 2}, .resolution = 8, .probesPerFrame = 4, .bounces = 2}));
            fixture.frames(frames);

            shown = false;
            fixture.frames(hidden);
            world = std::make_shared<RenderWorld3D>();
            static_cast<void>(addAt({}, Material3D::create()));
            fixture.frames(1);
            shown = true;
            fixture.frames(2);
            ASSERT_EQ(fixture.engine().getError(), nullptr);
            EXPECT_GT(getRenderer().getStats().drawCalls, 0U);
        }
    }
}

// A grid of light probes that follows its world lights before the app shows, sends no more rays in a frame than the quality gives, and comes to rest while the world holds still, when a frame sends no ray, asks for no other frame and allocates nothing. A change of the world, of its lights or of the grid sends the rays again.
TEST_F(Renderer3DTest, FollowsItsWorldWithTheRaysOfAGridUntilTheWorldHoldsStill) {
    using Update = lighting3d::LightProbeGrid3D::Update;
    constexpr int kBudget = 2048;
    getRenderer().setQuality({.lightProbes = {.raysPerFrame = kBudget}});
    const MeshInstance3D box = addAt({}, Material3D::create());
    const LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 2.0F, 0.0F}, .range = 10.0F});
    lighting3d::LightProbeGrid3D options{.size = {4.0F, 4.0F, 4.0F}, .counts = {4, 4, 4}, .update = Update::Live};
    const LightProbeGridInstance3D grid = world->addLightProbeGrid(options);
    renderWorldEachFrame();
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().lightProbeGrids == 1; }));
    EXPECT_TRUE(getRenderer().isAwaitingProbes());
    EXPECT_FALSE(fixture.engine().isFrameComplete());
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isAwaitingProbes(); }));

    // clang-format off
    const auto countRaysToRest = [this] {
        std::size_t rays = 0;
        EXPECT_TRUE(fixture.frameUntil([this, &rays] {
            const std::size_t sent = getRenderer().getStats().lightProbeRays;
            EXPECT_LE(sent, static_cast<std::size_t>(kBudget));
            rays += sent;
            return !getRenderer().isCapturingProbes();
        }));
        return rays;
    };
    // clang-format on
    fixture.frames(2);
    EXPECT_GT(countRaysToRest(), 0U);
    fixture.frames(4);
    {
        const test::AllocationTracker still;
        fixture.frames(4);
        EXPECT_EQ(still.getTotal(), 0U);
    }
    EXPECT_EQ(getRenderer().getStats().lightProbeRays, 0U);
    EXPECT_EQ(getRenderer().getStats().lightProbeFaces, 0U);

    world->setTransform(box, placedAt({0.5F, 0.0F, 0.0F}));
    fixture.frames(1);
    EXPECT_GT(countRaysToRest(), 0U);

    world->setLight(lamp, {.type = lighting3d::Light3D::Type::Point, .intensity = 0.0F, .position = {0.0F, 2.0F, 0.0F}, .range = 10.0F});
    fixture.frames(1);
    EXPECT_GT(countRaysToRest(), 0U);

    options.priority = 1;
    options.levels = 2;
    world->setLightProbeGrid(grid, options);
    fixture.frames(1);
    EXPECT_GT(countRaysToRest(), 0U);

    options.position = {2.0F, 0.0F, 0.0F};
    world->setLightProbeGrid(grid, options);
    fixture.frames(1);
    EXPECT_GT(countRaysToRest(), 0U);

    // A pass over the grid of the higher priority takes more than the budget, and a world that changes in every frame never lets it rest, so the other grid takes its light in the turns of those that waited.
    ASSERT_FALSE(getRenderer().isAwaitingProbes());
    static_cast<void>(world->addLightProbeGrid({.size = {2.0F, 2.0F, 2.0F}, .counts = {2, 2, 2}, .update = Update::Live}));
    fixture.frames(1);
    ASSERT_TRUE(getRenderer().isAwaitingProbes());
    float place = 0.0F;
    // clang-format off
    EXPECT_TRUE(fixture.frameUntil([this, &box, &place] {
        place = place > 0.5F ? 0.0F : place + 0.01F;
        world->setTransform(box, placedAt({place, 0.0F, 0.0F}));
        return !getRenderer().isAwaitingProbes();
    }));
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Lightmaps bake one after another without a view that draws, each of its own size, tell how far they came and answer once, while one whose owner ended never answers and lets the next one go on, also when the owner ends in the frame that brings the answer.
TEST_F(Renderer3DTest, BakesTheLightmapsOfAnInstanceOneAfterAnother) {
    MeshData3D data = Primitives3D::plane({.size = {4.0F, 4.0F}});
    data.uv1 = data.uv0;
    const MeshInstance3D floor = world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data, {.dynamic = true}), .materials = {Material3D::create()}});

    std::vector<std::string> answers;
    std::vector<float> shares;
    std::optional<core::LifetimeSource> leaving{std::in_place};
    const core::LifetimeSource staying;
    // clang-format off
    const auto bake = [this, floor, &answers, &shares](int side, core::Lifetime owner) {
        getRenderer().bakeLightmap(world, floor, {.width = side, .height = side, .samples = 16}, [&answers, side](const core::Result<LightmapBake3D::Result>& result) {
            answers.push_back(result.isOk() ? std::format("{} {} {}", side, result.getValue().width, result.getValue().texels.size()) : result.getFailure().message);
        }, [&shares](float share) { shares.push_back(share); }, std::move(owner));
    };
    bake(8, leaving->getLifetime());
    bake(16, staying.getLifetime());
    bake(64, staying.getLifetime());
    ASSERT_TRUE(fixture.frameUntil([&shares] { return !shares.empty(); }));
    // clang-format on
    leaving.reset();
    shares.clear();
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isBakingLightmaps(); }));
    EXPECT_EQ(answers, (std::vector<std::string>{"16 16 1024", "64 64 16384"}));
    ASSERT_FALSE(shares.empty());
    EXPECT_GE(*std::ranges::min_element(shares), 0.0F);
    EXPECT_LE(*std::ranges::max_element(shares), 1.0F);

    // Both bakes end without their mesh, the first one in the frame before the drawing that ends its owner.
    bool ending = false;
    // clang-format off
    drawEachFrame([&leaving, &ending](core::Engine&) {
        if (ending) {
            leaving.reset();
        }
    });
    // clang-format on
    fixture.frames(2);
    answers.clear();
    leaving.emplace();
    bake(8, leaving->getLifetime());
    bake(16, staying.getLifetime());
    world->remove(floor);
    fixture.frames(1);
    ending = true;
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isBakingLightmaps(); }));
    EXPECT_EQ(answers.size(), 1U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A frame that fails after it planned work for the light of a world, such as one whose pass of a plugin throws, sends none of it, so the frames after it send all of it again instead of leaving a side of a capture, a part of a grid, a sample of a bake or a block of a volume without its light.
TEST_F(Renderer3DTest, SendsTheWorkOfTheLightAgainThatAFrameThatFailedPlanned) {
    struct Case {
        std::string_view name;
        std::function<void()> prepare;
        std::function<void()> change;
        std::function<void()> undo;
        std::function<std::size_t()> countWork;
    };

    using Update = lighting3d::LightProbeGrid3D::Update;
    ReflectionProbeInstance3D probe;
    LightProbeGridInstance3D grid;
    MeshInstance3D floor;
    lighting3d::LightProbeGrid3D options{.size = {4.0F, 4.0F, 4.0F}, .counts = {4, 4, 4}, .update = Update::Live};
    // clang-format off
    const auto isResting = [this] { return !getRenderer().isCapturingProbes() && !getRenderer().isBakingLightmaps(); };
    const auto show = [this, &isResting] {
        static_cast<void>(addAt({}, Material3D::create()));
        renderWorldEachFrame();
        EXPECT_TRUE(fixture.frameUntil([&isResting] { return !isResting(); }));
    };
    const auto countDispatches = [this] { return static_cast<std::size_t>(getGpu().getLastFrame().dispatches); };
    const auto moveGrid = [&](float x) {
        options.position = {x, 0.0F, 0.0F};
        world->setLightProbeGrid(grid, options);
    };

    // The faces and the rays count themselves, a bake without a view sends every dispatch of its frames, whose pace a long frame time keeps from following the clock, and the budget of the voxels lights every block of the volume once in each frame, so the frames count its rounds.
    // A reflection probe hears that it has to capture again as a view draws it, and the frame after that one draws the first faces.
    const std::array<Case, 4> cases{
        Case{
            .name = "The faces of a reflection probe",
            .prepare = [&] {
                probe = world->addReflectionProbe({.size = {3.0F, 3.0F, 3.0F}, .resolution = 16, .facesPerFrame = 2});
                show();
            },
            .change = [&] {
                world->refreshReflectionProbe(probe);
                fixture.frames(1);
            },
            .undo = [] {},
            .countWork = [&] { return getRenderer().getStats().reflectionProbeFaces; },
        },
        Case{
            .name = "The rays of a live grid whose light moves along",
            .prepare = [&] {
                grid = world->addLightProbeGrid(options);
                show();
            },
            .change = [&] { moveGrid(2.0F); },
            .undo = [&] { moveGrid(0.0F); },
            .countWork = [&] { return getRenderer().getStats().lightProbeRays; },
        },
        Case{
            .name = "The blocks of a volume of voxels",
            .prepare = [&] {
                getRenderer().setQuality({.voxels = {.resolution = Quality3D::Voxels::kMinResolution, .blocksPerFrame = Quality3D::Voxels::kMaxBlocks}});
                camera.effects = {"voxelGlobalIllumination"};
                show();
            },
            .change = [&] { camera.position.x = 4.0F; },
            .undo = [&] { camera.position.x = 0.0F; },
            .countWork = [] { return std::size_t{1}; },
        },
        Case{
            .name = "The paths of a lightmap",
            .prepare = [&] {
                drawEachFrame([](core::Engine&) {});
                fixture.frames(2);
                MeshData3D data = Primitives3D::plane({.size = {4.0F, 4.0F}});
                data.uv1 = data.uv0;
                floor = world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data, {.dynamic = true}), .materials = {Material3D::create()}});
            },
            .change = [&] {
                getRenderer().bakeLightmap(world, floor, {.width = 64, .height = 64, .samples = 16, .frameTime = 10.0F}, [](const core::Result<LightmapBake3D::Result>& result) { EXPECT_TRUE(result.isOk()) << result.getFailure().message; });
                EXPECT_TRUE(fixture.frameUntil([&] { return countDispatches() > 0; }));
            },
            .undo = [] {},
            .countWork = countDispatches,
        },
    };
    // clang-format on

    test::FailingSource source;
    fixture.engine().getFrameComposer().addSource(source);
    for (const Case& entry : cases) {
        SCOPED_TRACE(entry.name);
        world = std::make_shared<RenderWorld3D>();
        entry.prepare();
        EXPECT_TRUE(fixture.frameUntil(isResting));
        std::array<std::size_t, 2> work{};
        for (const bool fails : {false, true}) {
            entry.change();
            if (fails) {
                source.failing = test::FailingSource::Step::Upload;
                fixture.frames(1);
                source.failing = test::FailingSource::Step::None;
                EXPECT_TRUE(fixture.engine().clearError());
            }

            fixture.frames(1);
            // clang-format off
            EXPECT_TRUE(fixture.frameUntil([&] {
                work[fails ? 1 : 0] += entry.countWork();
                return isResting();
            }));
            // clang-format on
            entry.undo();
            fixture.frames(1);
            EXPECT_TRUE(fixture.frameUntil(isResting));
        }

        EXPECT_GT(work[0], 0U);
        EXPECT_GE(work[1], work[0]);
    }

    fixture.engine().getFrameComposer().removeSource(source);
}

// The bake of a lightmap says at the call what it cannot bake.
TEST_F(Renderer3DTest, RefusesLightmapsThatItCannotBake) {
    // clang-format off
    const auto refusal = [this](MeshInstance3D instance, LightmapBake3D options) {
        try {
            getRenderer().bakeLightmap(world, instance, std::move(options), [](const core::Result<LightmapBake3D::Result>&) {});
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on
    MeshData3D data = Primitives3D::plane({});
    data.uv1 = data.uv0;
    const Mesh3D unwrapped = Mesh3D::create(fixture.engine().getGraphics(), data);
    const MeshInstance3D floor = world->add({.mesh = unwrapped, .materials = {Material3D::create()}});
    const LightInstance3D lamp = world->addLight({});
    EXPECT_NE(refusal(addAt({}, Material3D::create()), {.width = 8, .height = 8}).find("Unwrap the mesh before the world takes it."), std::string::npos);
    EXPECT_NE(refusal(floor, {.width = 8}).find("from 1 to 4096 texels, but they are 8 and 0."), std::string::npos);
    EXPECT_NE(refusal(floor, {.width = 8, .height = 8, .baked = {lamp}, .realTime = {lamp}}).find("one stands in both lists"), std::string::npos);
    EXPECT_NE(refusal(floor, {.width = 8, .height = 8, .copy = 0}).find("so its lightmap names none."), std::string::npos);

    world->setBatch(floor, {.transforms = {placedAt({}), placedAt({2.0F, 0.0F, 0.0F})}});
    EXPECT_NE(refusal(floor, {.width = 8, .height = 8}).find("names one of the 2 copies"), std::string::npos);
    world->removeLight(lamp);
    EXPECT_NE(refusal(floor, {.width = 8, .height = 8, .copy = 1, .baked = {lamp}}).find("Name only lights that the world of the mesh holds."), std::string::npos);
    EXPECT_FALSE(getRenderer().isBakingLightmaps());
}

// A view takes at most the grids of light probes that its programs hold, and counts the ones it leaves out.
TEST_F(Renderer3DTest, TakesTheGridsOfLightProbesThatItSeesUpToItsLimit) {
    static_cast<void>(addAt({}, Material3D::create()));
    const lighting3d::LightProbes3D probes({.harmonics = std::vector<lighting3d::LightHarmonics3D>(8)});
    for (std::size_t index = 0; index < RenderWorld3D::kMaxViewLightProbeGrids + 2; ++index) {
        static_cast<void>(world->addLightProbeGrid({.position = {static_cast<float>(index) * 0.001F, 0.0F, 0.0F}, .probes = probes}));
    }

    static_cast<void>(world->addLightProbeGrid({.probes = probes, .visible = false}));
    renderWorldEachFrame();
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().lightProbeGrids > 0; }));
    const Renderer3D::Stats& stats = getRenderer().getStats();
    EXPECT_EQ(stats.lightProbeGrids, RenderWorld3D::kMaxViewLightProbeGrids);
    EXPECT_EQ(stats.lightProbeGridsCut, 2U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A view takes at most the volumes of fog that its tier holds and counts the ones it leaves out, while those behind the camera, those that its layers hide and those that hold nothing take no place.
TEST_F(Renderer3DTest, TakesTheFogVolumesThatItSeesUpToItsLimit) {
    static_cast<void>(addAt({}, Material3D::create()));
    const std::size_t most = getRenderer().getTier() == Tier3D::Modern ? RenderWorld3D::kMaxViewFogVolumes : RenderWorld3D::kMaxPortableViewFogVolumes;
    std::vector<FogVolumeInstance3D> smoke;
    for (std::size_t index = 0; index < most + 2; ++index) {
        smoke.push_back(world->addFogVolume({.position = {static_cast<float>(index) * 0.001F, 0.0F, 0.0F}}));
    }

    static_cast<void>(world->addFogVolume({.visible = false}));
    static_cast<void>(world->addFogVolume({.density = 0.0F}));
    static_cast<void>(world->addFogVolume({.layers = 0}));
    static_cast<void>(world->addFogVolume({.position = {0.0F, 0.0F, 500.0F}}));
    renderWorldEachFrame();
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().fogVolumes > 0; }));
    EXPECT_EQ(getRenderer().getStats().fogVolumes, most);
    EXPECT_EQ(getRenderer().getStats().fogVolumesCut, 2U);

    for (const FogVolumeInstance3D volume : smoke) {
        world->removeFogVolume(volume);
    }

    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().fogVolumes, 0U);
    EXPECT_EQ(getRenderer().getStats().fogVolumesCut, 0U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Lit and unlit surfaces draw with programs of their own, and a lit mesh with normals with another one than a lit mesh without them.
TEST_F(Renderer3DTest, DrawsLitAndUnlitSurfacesWithProgramsOfTheirOwn) {
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.normals = {{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}};
    data.indices = {0, 1, 2};
    const Mesh3D smooth = Mesh3D::create(fixture.engine().getGraphics(), data);
    const Material3D lit = Material3D::create();
    const Material3D unlit = Material3D::create({.model = Material3D::Model::Unlit});
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, lit));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, unlit));
    static_cast<void>(world->add({.mesh = smooth, .materials = {lit}, .transform = placedAt({1.0F, 0.0F, 0.0F})}));
    static_cast<void>(world->add({.mesh = smooth, .materials = {unlit}, .transform = placedAt({1.0F, 1.0F, 0.0F})}));
    renderWorldEachFrame();
    fixture.frames(1);

    EXPECT_EQ(getRenderer().getStats().pipelineChanges, 4U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 4);
}

// A surface without tone mapping draws after the surfaces of its view in a pass of its own, which clears its layer, while the pass of the view draws the toned surfaces alone, and a material that transmits light keeps its tone mapping.
TEST_F(Renderer3DTest, DrawsTheSurfacesWithoutToneMappingInAPassOfTheirOwn) {
    const Material3D toned = Material3D::create();
    static_cast<void>(addAt({-0.5F, 0.0F, 0.0F}, toned));
    renderWorldEachFrame();
    fixture.frames(1);
    const std::size_t passes = getGpu().getLastFrame().passes.size();

    const Material3D untoned = Material3D::create({.model = Material3D::Model::Unlit, .toneMapped = false});
    static_cast<void>(addAt({0.5F, 0.0F, 0.0F}, untoned));
    fixture.frames(1);
    const std::vector<gpu::NullDevice::PassRecord>& drawn = getGpu().getLastFrame().passes;

    // The samples of the view resolve in a pass between the view and the pass of the surfaces without tone mapping.
    ASSERT_EQ(drawn.size(), passes + 2);
    EXPECT_EQ(drawn[0].draws, 1);
    EXPECT_EQ(drawn[2].draws, 1);
    EXPECT_EQ(drawn[2].colors, 1U);
    EXPECT_EQ(drawn[2].clear, math::Color::transparent());
    EXPECT_EQ(drawn[2].groups, drawn[0].groups);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_THROW(static_cast<void>(Material3D::create({.transmission = 0.5F, .toneMapped = false})), std::invalid_argument);
}

// A surface without tone mapping that leaves the view and comes back, such as a label at the edge of the screen, makes no image again, whatever the samples of the view, and its image leaves once none drew for a while.
TEST_F(Renderer3DTest, KeepsTheImagesOfAViewWhileASurfaceWithoutToneMappingComesAndLeaves) {
    static_cast<void>(addAt({-0.5F, 0.0F, 0.0F}, Material3D::create()));
    const MeshInstance3D label = addAt({0.5F, 0.0F, 0.0F}, Material3D::create({.model = Material3D::Model::Unlit, .toneMapped = false}));
    renderWorldEachFrame();
    for (const int samples : {1, 4}) {
        camera.samples = samples;
        world->setVisible(label, true);
        fixture.frames(4);
        const std::uint64_t made = getGpu().getMadeImageCount();
        const std::size_t held = getGpu().getImageCount();
        for (const bool visible : {false, true, false, true}) {
            world->setVisible(label, visible);
            fixture.frames(2);
        }

        EXPECT_EQ(getGpu().getMadeImageCount(), made) << samples;
        world->setVisible(label, false);
        fixture.frames(200);
        EXPECT_LT(getGpu().getImageCount(), held) << samples;
    }

    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A camera with logarithmic depth draws every kind of surface through the programs that write their own depth, whose blocks match what the view sends them.
TEST_F(Renderer3DTest, DrawsAViewWithLogarithmicDepthThroughProgramsOfItsOwn) {
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.model = Material3D::Model::Unlit})));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Mask})));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional}));
    camera.logarithmicDepth = true;
    camera.farPlane = 1.0e7F;
    renderWorldEachFrame();
    fixture.frames(1);

    EXPECT_EQ(getRenderer().getStats().instances, 3U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 3);
}

// Lit materials with different textures past their base color share one program and its pipeline, which reads a white texture for each texture a material lacks, and a mesh with tangents takes a program of its own.
TEST_F(Renderer3DTest, SharesOneProgramBetweenMaterialsWithDifferentTextures) {
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.normals.assign(3, {0.0F, 0.0F, 1.0F});
    data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {0.5F, 0.0F}};
    data.indices = {0, 1, 2};
    const Mesh3D flat = Mesh3D::create(fixture.engine().getGraphics(), data);
    data.generateTangents();
    const Mesh3D tangent = Mesh3D::create(fixture.engine().getGraphics(), data);
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(1, 1, math::Color::white(), {.colorSpace = graphics::Texture::ColorSpace::Linear});
    const Material3D bumpy = Material3D::create({.normalTexture = texture});
    const Material3D glowing = Material3D::create({.emissiveTexture = texture});
    static_cast<void>(world->add({.mesh = flat, .materials = {bumpy}, .transform = placedAt({-1.0F, 0.0F, 0.0F})}));
    static_cast<void>(world->add({.mesh = flat, .materials = {glowing}, .transform = placedAt({0.0F, 0.0F, 0.0F})}));
    static_cast<void>(world->add({.mesh = tangent, .materials = {bumpy}, .transform = placedAt({1.0F, 0.0F, 0.0F})}));
    renderWorldEachFrame();
    fixture.frames(1);

    EXPECT_EQ(getRenderer().getStats().pipelineChanges, 2U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 3);
}

// A double-sided blended surface draws twice, its back faces and then its front faces, or once with both faces where its material asks for a single pass, a blended surface whose depth draws first draws its depth and then its color, and a hashed surface draws with the masked ones before the background, writes the G-buffer and casts its shadow, while a blended surface casts into the transmittance map.
TEST_F(Renderer3DTest, DrawsBlendedSurfacesByTheirFacesAndTheirDepthAndHashedOnesWithTheMaskedOnes) {
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .doubleSided = true})));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .depthWrite = Material3D::DepthWrite::Prepass})));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .depthWrite = Material3D::DepthWrite::Prepass, .doubleSided = true})));
    static_cast<void>(addAt({0.0F, 1.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .doubleSided = true, .singlePass = true})));
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 7);

    world = std::make_shared<RenderWorld3D>();
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Hashed})));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})));
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    camera.clear = Camera3D::Clear::Image;
    camera.background.image = fixture.engine().getGraphics().createTexture(4, 2, math::Color::white());
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red});
    const core::Connection connection = getRenderer().addEffect("recorded", effect);
    camera.effects = {"recorded"};
    fixture.frames(1);

    // The shadows take the hashed surface alone, the transmittance map then takes the blended surface after the clear of each cascade, the G-buffer takes the hashed surface, and the view draws it, the background and the blended surface.
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_GE(frame.passes.size(), 4U);
    EXPECT_GE(frame.passes[0].draws, 1);
    EXPECT_GE(frame.passes[1].draws, 2);
    EXPECT_EQ(frame.passes[2].draws, 1);
    EXPECT_EQ(frame.passes[3].draws, 3);
}

// A transmissive volume whose material asks for caustics draws its part of the transmittance map after the depths of the cascades of its light, which its caster reads through the bindings of its caustics variant, and a volume without them draws there too.
TEST_F(Renderer3DTest, FocusesTheCausticsOfAVolumeAfterTheDepthsOfTheCascadesOfItsLight) {
    static_cast<void>(addAt({0.0F, -1.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create({.transmission = 1.0F, .refraction = Material3D::Refraction::Sphere, .thickness = 0.5F, .caustics = true})));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.transmission = 1.0F, .refraction = Material3D::Refraction::Sphere, .thickness = 0.5F})));
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(1);

    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_GE(frame.passes.size(), 2U);
    EXPECT_EQ(frame.passes[0].colors, 0U);
    EXPECT_GE(frame.passes[0].draws, 1);
    EXPECT_EQ(frame.passes[1].colors, 1U);
    EXPECT_EQ(frame.passes[1].format, gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_GE(frame.passes[1].draws, 3);
}

// A transmissive surface that its alpha cuts draws in the transmissive pass, casts into the transmittance map, with its caustics too, and draws under the outline of its instance, plain or with the projection of a layered material, on a mesh without texture coordinates and with skin and morph targets.
TEST_F(Renderer3DTest, DrawsTransmissiveSurfacesThatTheirAlphaCuts) {
    static_cast<void>(addAt({0.0F, -1.0F, 0.0F}, Material3D::create()));
    const Mesh3D deformed = makeDeformed();
    for (const Material3D::AlphaMode mode : {Material3D::AlphaMode::Mask, Material3D::AlphaMode::Hashed}) {
        for (const Material3D::Projection projection : {Material3D::Projection::Uv, Material3D::Projection::World}) {
            for (const bool caustics : {false, true}) {
                const Material3D glass = Material3D::create({.projection = projection, .alphaMode = mode, .transmission = 1.0F, .refraction = Material3D::Refraction::Sphere, .thickness = 0.5F, .caustics = caustics});
                world->setOutline(addAt({-1.0F, 0.0F, 0.0F}, glass), RenderWorld3D::Outline{});
                static_cast<void>(world->add({.mesh = deformed, .materials = {glass}, .transform = placedAt({1.0F, 0.0F, 0.0F})}));
            }
        }
    }

    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(getGpu().getLastFrame().mipmapGenerations, 1);
}

// A transmissive volume whose material asks for caustics under a sun of the variance filter draws its part of the transmittance map of each cascade in a pass of its own right after the moments of that cascade, which its caster reads through the bindings of its caustics variant, and the cascades draw no such pass once the volume casts no shadow.
TEST_F(Renderer3DTest, FocusesTheCausticsOfAVolumeAfterTheMomentsOfEachCascadeOfItsLight) {
    static_cast<void>(addAt({0.0F, -1.0F, 0.0F}, Material3D::create()));
    const MeshInstance3D glass = addAt({-1.0F, 0.0F, 0.0F}, Material3D::create({.transmission = 1.0F, .refraction = Material3D::Refraction::Sphere, .thickness = 0.5F, .caustics = true}));
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true, .shadowFilter = lighting3d::Light3D::ShadowFilter::Vsm}));
    renderWorldEachFrame();
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    const std::size_t focused = getGpu().getLastFrame().passes.size();

    world->setCastsShadows(glass, false);
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_GT(focused, getGpu().getLastFrame().passes.size());
}

// A view with a transmissive surface draws its G-buffer first, whose depth of the opaque surfaces tells the transmissive surface where the light behind it comes from, ends its pass after the sky, copies its light into an image whose smaller levels the device fills, and draws the transmissive surface and the blended ones over the copy in a second pass.
TEST_F(Renderer3DTest, CopiesTheLightOfAViewBehindItsTransmissiveSurfaces) {
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.transmission = 1.0F, .thickness = 0.5F})));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})));
    renderWorldEachFrame();
    fixture.frames(1);

    // The G-buffer holds the opaque surface alone, and the samples of the view resolve before the copy and again after the second pass.
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_GE(frame.passes.size(), 6U);
    EXPECT_EQ(frame.passes[0].draws, 1);
    EXPECT_EQ(frame.passes[1].draws, 1);
    EXPECT_EQ(frame.passes[2].draws, 1);
    EXPECT_EQ(frame.passes[3].draws, 1);
    EXPECT_EQ(frame.passes[4].draws, 2);
    EXPECT_EQ(frame.passes[5].draws, 1);
    EXPECT_EQ(frame.mipmapGenerations, 1);
}

// A camera that weighs its blended surfaces draws the others in the pass of its view, adds the weighted ones into their sums and multiplies their revealage in two passes of their own, and lays them over the view in a pass that also draws the overlays, while a blended surface that writes its depth stays sorted in the pass of the view and a camera that sorts draws one pass.
TEST_F(Renderer3DTest, WeighsTheBlendedSurfacesOfACameraInPassesOfTheirOwn) {
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})));
    static_cast<void>(addAt({0.5F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .depthWrite = Material3D::DepthWrite::Always})));
    static_cast<void>(addAt({0.0F, 1.0F, 0.0F}, Material3D::create({.overlay = true})));
    camera.transparency = Camera3D::Transparency::Weighted;
    renderWorldEachFrame();
    fixture.frames(1);

    const gpu::NullDevice::FrameRecord& weighted = getGpu().getLastFrame();
    ASSERT_GE(weighted.passes.size(), 4U);
    EXPECT_EQ(weighted.passes[0].draws, 2);
    EXPECT_EQ(weighted.passes[1].draws, 2);
    EXPECT_EQ(weighted.passes[2].draws, 2);
    EXPECT_EQ(weighted.passes[3].draws, 2);

    camera.transparency = Camera3D::Transparency::Sorted;
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 5);
}

// The cascades of a sun fit what the view holds, so a long thin caster alone in the view, such as a cable that hangs across the light, takes a cascade thousands of times longer than it is high, which a masked surface draws into like into any other.
TEST_F(Renderer3DTest, DrawsAMaskedCasterAsThinAsACableIntoTheCascadesOfItsSun) {
    static_cast<void>(world->add({.mesh = mesh, .materials = {Material3D::create({.alphaMode = Material3D::AlphaMode::Mask})}, .transform = math::Mat4::compose({0.0F, 0.0F, -50.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), -0.62F), {30.0F, 0.02F, 1.0F})}));
    static_cast<void>(world->addLight({.direction = {0.5F, -1.0F, -0.7F}, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_GE(getRenderer().getStats().shadowCasters, 1U);
}

// The casters of a spot light draw into its tile of one shadow atlas and those of a sun of four cascades into theirs, in two passes before the view, an instance that casts no shadow stays out of them, the casters that share a submesh draw in one draw, and a world whose lights cast no shadows draws no such pass. A tile clears to the farthest depth through one draw before its casters draw, since the atlas keeps the tiles of spot and point lights, which draw again only when what they show changes.
TEST_F(Renderer3DTest, DrawsTheShadowsOfTheLightsIntoOneAtlasBeforeTheView) {
    const Material3D solid = Material3D::create();
    const Material3D glass = Material3D::create({.alphaMode = Material3D::AlphaMode::Blend});
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, solid));
    const MeshInstance3D ghost = addAt({0.5F, 0.0F, 0.0F}, solid);
    world->setCastsShadows(ghost, false);
    const MeshInstance3D pane = addAt({-0.5F, 0.0F, 0.0F}, glass);
    world->setCastsShadows(pane, false);
    const LightInstance3D sun = world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(1);

    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 5U);
    EXPECT_FALSE(frame.passes[0].swapchain);
    EXPECT_FALSE(frame.passes[1].swapchain);
    EXPECT_EQ(frame.passes[0].draws, 2);
    EXPECT_EQ(frame.passes[2].draws, 2);
    EXPECT_EQ(frame.passes[2].instances, 3);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 5U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 0U);
    const int cascadeCasters = frame.passes[1].instances - kCascadeClears;
    EXPECT_EQ(getRenderer().getStats().shadowCasters, static_cast<std::size_t>(cascadeCasters) + 1U);
    const int cascadeDraws = frame.passes[1].draws;
    EXPECT_GE(cascadeCasters, 1);

    // The instance that casts its shadow again draws into the tile of the spot light and into the cascades with its neighbor, in the same draws.
    world->setCastsShadows(ghost, true);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].instances, 3);
    EXPECT_EQ(getGpu().getLastFrame().passes[1].instances, kCascadeClears + cascadeCasters * 2);
    EXPECT_EQ(getGpu().getLastFrame().passes[1].draws, cascadeDraws);

    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 4U);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 4U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);

    lighting3d::Light3D options = world->getLight(sun);
    options.castsShadows = false;
    world->setLight(sun, options);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);
}

// The maps of a sun fill the whole atlas, so a view draws them only while they show: not for a sun without light, for shadows without strength or where nothing casts, and again as soon as one of them changes.
TEST_F(Renderer3DTest, DrawsTheShadowMapsOfASunOnlyWhileTheyShow) {
    const MeshInstance3D caster = addAt({0.0F, 0.0F, 0.0F}, Material3D::create());
    const lighting3d::Light3D day{.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true};
    const LightInstance3D sun = world->addLight(day);
    renderWorldEachFrame();
    // clang-format off
    const auto countMaps = [this] {
        fixture.frames(3);
        return std::ranges::count(getGpu().getLastFrame().passes, "haylen-shadows3d-pass", &gpu::NullDevice::PassRecord::label);
    };
    // clang-format on
    EXPECT_EQ(countMaps(), 1);

    std::array<lighting3d::Light3D, 3> hidden{day, day, day};
    hidden[0].intensity = 0.0F;
    hidden[1].shadowIntensity = 0.0F;
    hidden[2].color = math::Color{0.0F, 0.0F, 0.0F, 1.0F};
    for (const lighting3d::Light3D& light : hidden) {
        world->setLight(sun, light);
        EXPECT_EQ(countMaps(), 0);
        world->setLight(sun, day);
        EXPECT_EQ(countMaps(), 1);
    }

    world->setCastsShadows(caster, false);
    EXPECT_EQ(countMaps(), 0);
    world->setCastsShadows(caster, true);
    EXPECT_EQ(countMaps(), 1);
}

// The images of the shadows go once no view casts shadows for a while, so an app that leaves a scene of 3D keeps none of them, and the next scene draws every tile again into new ones.
TEST_F(Renderer3DTest, GivesTheImagesOfTheShadowsBackOnceNoViewCastsThem) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true, .shadowFilter = lighting3d::Light3D::ShadowFilter::Pcss}));
    bool shows = true;
    // clang-format off
    drawEachFrame([this, &shows](core::Engine& engine) {
        if (shows) {
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }
    });

    const auto countShadowImages = [this] {
        std::vector<graphics::Texture> textures;
        fixture.engine().getGraphics().readTextures(textures);
        return std::ranges::count_if(textures, [](const graphics::Texture& texture) { return texture.getWidth() >= 2048; });
    };
    // clang-format on

    for (int scene = 0; scene < 2; ++scene) {
        shows = true;
        fixture.frames(1);
        EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U) << "in scene " << scene;
        EXPECT_EQ(countShadowImages(), 2) << "in scene " << scene;

        shows = false;
        fixture.frames(static_cast<int>(ShadowMaps3D::kIdleFrames));
        EXPECT_EQ(countShadowImages(), 2) << "in scene " << scene;
        fixture.frames(2);
        EXPECT_EQ(countShadowImages(), 0) << "in scene " << scene;
    }

    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The shadow of a surface that a texture cuts draws again after each frame that draws into that texture, and the atlas keeps it in the frames between them.
TEST_F(Renderer3DTest, DrawsAShadowAgainOnceTheTextureThatCutsItsCasterDrew) {
    const graphics::RenderTarget drawn = fixture.engine().getGraphics().createRenderTarget(2, 2);
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.baseColorTexture = drawn.getTexture(), .alphaMode = Material3D::AlphaMode::Mask})));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true}));
    bool drawsTarget = false;
    drawWithTarget(drawn, drawsTarget);
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);

    drawsTarget = true;
    fixture.frames(1);
    drawsTarget = false;
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);
}

// A view gives the tiles of its spot and point lights up to 128 tiles, by the order in which it takes its lights, and a light past the last free tile lights the view without shadows.
TEST_F(Renderer3DTest, LightsWithoutShadowsPastTheLastFreeTile) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    for (int index = 0; index < 21; ++index) {
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 30.0F, .position = {static_cast<float>(index % 7) - 3.0F, 2.0F, static_cast<float>(index / 7) - 1.0F}, .castsShadows = true}));
    }

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .intensity = 20.0F, .position = {0.0F, 3.0F, 0.0F}, .castsShadows = true}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 10.0F, .position = {0.0F, 2.0F, 1.0F}, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 127U);
}

// The atlas keeps the tile of a light while neither the light nor a caster in its tile changes what the tile shows: a caster that moves draws only the tile of the light that sees it, a change of the light that the tile does not show draws nothing, nor does a clip group that cuts no shadow, and a light that moves or takes another filter draws its own tile again.
TEST_F(Renderer3DTest, KeepsTheTilesOfStillLightsAndDrawsOnlyWhatChanged) {
    const Material3D solid = Material3D::create();
    const MeshInstance3D left = addAt({-5.0F, 0.0F, 0.0F}, solid);
    static_cast<void>(addAt({5.0F, 0.0F, 0.0F}, solid));
    const LightInstance3D leftSpot = world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {-5.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true});
    const LightInstance3D rightSpot = world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {5.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true});
    camera.position = {0.0F, 0.0F, 20.0F};
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 2U);
    const std::size_t passes = getGpu().getLastFrame().passes.size();

    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 2U);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), passes - 1);

    world->setTransform(left, placedAt({-5.0F, 0.5F, 0.0F}));
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);

    lighting3d::Light3D right = world->getLight(rightSpot);
    right.intensity = 4.0F;
    world->setLight(rightSpot, right);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);

    right.position = {5.0F, 4.0F, 0.0F};
    world->setLight(rightSpot, right);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);

    lighting3d::Light3D leftLight = world->getLight(leftSpot);
    leftLight.shadowFilter = lighting3d::Light3D::ShadowFilter::Pcss;
    world->setLight(leftSpot, leftLight);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);

    ClipGroups3D::Options section{.planes = {{.normal = {1.0F, 0.0F, 0.0F}, .distance = -5.0F}}};
    const ClipGroup3D group = world->addClipGroup(section);
    world->joinClipGroup(left, group);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);

    section.planes[0].distance = -5.1F;
    world->setClipGroup(group, section);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);

    section.shadows = true;
    world->setClipGroup(group, section);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);
}

// A background with a depth draws it before the surfaces of the view, with the background image of a view that clears to one, which then takes no draw of its own in the sky queue, and only into the depth of a view that clears to a color, while a camera with logarithmic depth or an oblique plane cannot take it.
TEST_F(Renderer3DTest, DrawsTheDepthOfTheBackgroundBeforeTheSurfaces) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    graphics::Device& graphics = fixture.engine().getGraphics();
    const std::array<std::uint16_t, 4> meters{math::HalfFloat::fromFloat(2.0F), math::HalfFloat::fromFloat(2.0F), 0, math::HalfFloat::fromFloat(6.0F)};
    camera.background.depth = graphics.createDynamicDistanceTexture(2, 2, meters);
    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_TRUE(refusal.empty());
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);
    const std::vector<gpu::Device::ColorMask>& masks = getGpu().getLastFrame().passes[0].masks;
    EXPECT_NE(std::ranges::find(masks, gpu::Device::ColorMask::None), masks.end());

    camera.clear = Camera3D::Clear::Image;
    camera.background.image = graphics.createTexture(4, 2, math::Color::white());
    fixture.frames(1);
    EXPECT_TRUE(refusal.empty());
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);

    camera.logarithmicDepth = true;
    fixture.frames(1);
    EXPECT_EQ(refusal, "A camera with logarithmic depth takes no depth of its background. Turn its logarithmic depth off, or take the depth of its background away.");

    camera.logarithmicDepth = false;
    camera.obliquePlane = math::Plane3D::fromNormal({0.0F, 0.0F, -1.0F}, 1.0F);
    fixture.frames(1);
    EXPECT_EQ(refusal, "A camera with an oblique plane takes no depth of its background, since the oblique plane bends the depth that the distances of the background turn into. Take the oblique plane or the depth of its background away.");
}

// A panorama in the background draws in the sky queue in the place of the flat image, while a panorama with a depth, which only a flat image of the view takes, and a rotation that is no number are refused.
TEST_F(Renderer3DTest, DrawsAPanoramaBackgroundAndRefusesItWithADepth) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    graphics::Device& graphics = fixture.engine().getGraphics();
    camera.clear = Camera3D::Clear::Image;
    camera.background.image = graphics.createTexture(4, 2, math::Color::white());
    camera.background.projection = Camera3D::BackgroundProjection::Equirect360;
    camera.background.layout = ImageLayout3D::TopAndBottom;
    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_TRUE(refusal.empty());
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);

    camera.background.rotation = std::numeric_limits<float>::quiet_NaN();
    fixture.frames(1);
    EXPECT_EQ(refusal, "The rotation of the background of a camera must be a finite number of radians.");

    camera.background.rotation = 0.0F;
    const std::array<std::uint16_t, 4> meters{math::HalfFloat::fromFloat(2.0F), math::HalfFloat::fromFloat(2.0F), 0, math::HalfFloat::fromFloat(6.0F)};
    camera.background.depth = graphics.createDynamicDistanceTexture(2, 2, meters);
    fixture.frames(1);
    EXPECT_EQ(refusal, "A panorama in the background of a camera takes no depth, which only a flat image of the view takes. Take the depth away, or make the background flat.");
}

// The pipelines of the surfaces compile in the background on a device that compiles them so, and a view of a frame that skipped a draw whose pipeline still compiled shows nothing, draws the tiles of its shadows again in the next frame and leaves the frame incomplete, until every pipeline it needs is ready.
TEST_F(Renderer3DTest, ShowsNothingWhileThePipelinesOfItsSurfacesCompile) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true}));
    getGpu().holdPipelines(true);
    renderWorldEachFrame();
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().isCompilingPipelines(); }));
    fixture.frames(1);
    EXPECT_TRUE(getRenderer().isCompilingPipelines());
    EXPECT_GT(getRenderer().getStats().waitingDraws, 0U);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);
    EXPECT_FALSE(fixture.engine().isFrameComplete());
    const gpu::NullDevice::FrameRecord& waiting = getGpu().getLastFrame();
    ASSERT_FALSE(waiting.passes.empty());
    EXPECT_TRUE(waiting.passes.back().swapchain);
    EXPECT_EQ(waiting.passes.back().draws, 0);

    getGpu().holdPipelines(false);
    fixture.frames(1);
    EXPECT_FALSE(getRenderer().isCompilingPipelines());
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);
    EXPECT_TRUE(fixture.engine().isFrameComplete());
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1);

    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A driver that refuses the pipeline of a surface costs the draws of that surface alone: the view shows without them, no frame fails, one line of the log names the shader, and a surface with a pipeline of its own still draws.
TEST_F(Renderer3DTest, LeavesOutOnlyTheDrawsWhosePipelineTheDriverRefuses) {
    int refusals = 0;
    // clang-format off
    test::LogListener listener([&refusals](core::Log::Level level, std::string_view line) {
        refusals += level == core::Log::Level::Error && line.find("refused the surface shader \"mesh3d\"") != std::string_view::npos ? 1 : 0;
    });
    // clang-format on
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    getGpu().holdPipelines(true);
    renderWorldEachFrame();
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().isCompilingPipelines(); }));
    getGpu().refusePipelines(true);
    getGpu().holdPipelines(false);
    getGpu().refusePipelines(false);
    fixture.frames(3);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_FALSE(getRenderer().isCompilingPipelines());
    EXPECT_TRUE(fixture.engine().isFrameComplete());
    EXPECT_EQ(refusals, 1);

    // The first pass draws the surfaces of the view, and the last one shows its image on the screen.
    ASSERT_FALSE(getGpu().getLastFrame().passes.empty());
    EXPECT_EQ(getGpu().getLastFrame().passes.front().draws, 0);
    EXPECT_TRUE(getGpu().getLastFrame().passes.back().swapchain);
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1);

    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.doubleSided = true})));
    ASSERT_TRUE(fixture.frameUntil([this] { return getGpu().getLastFrame().passes.front().draws == 1 || fixture.engine().getError() != nullptr; }));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A preparation whose passes fail as they draw ends with that failure, so it fails one frame and not every frame that comes after it.
TEST_F(Renderer3DTest, EndsAPreparationThatFailsAsItDraws) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red});
    effect->fails = true;
    const core::Connection connection = getRenderer().addEffect("recorded", effect);
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    camera.effects = {"recorded"};
    drawEachFrame([](core::Engine&) {});
    fixture.frames(1);

    std::string failure;
    const core::LifetimeSource owner;
    getRenderer().prepareWorld(world, camera, [&failure](const core::Result<void>& prepared) { failure = prepared.isOk() ? "none" : prepared.getFailure().message; }, owner.getLifetime());
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().getError() != nullptr; }));
    fixture.engine().recover();
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(failure.find("The recording effect fails."), std::string::npos) << failure;
    EXPECT_EQ(effect->runs, 1);
}

// A capture of the GPU shows the frame of 3D by its parts: the passes of a view stand in the groups of its steps, each effect in a group of its name, and the screen in its own group.
TEST_F(Renderer3DTest, NamesThePassesOfAViewByItsStepsInTheDebugGroupsOfTheFrame) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true}));
    camera.effects = {"ambientOcclusion"};
    camera.post.effects = {{"bloom"}};
    renderWorldEachFrame();
    fixture.frames(1);

    const std::vector<std::string> groups = getPassGroups();
    ASSERT_FALSE(groups.empty());
    for (const std::string_view group : {"haylen-view3d/haylen-shadows3d", "haylen-view3d/haylen-gbuffer3d", "haylen-view3d/haylen-effects3d/ambientOcclusion", "haylen-view3d/haylen-surfaces3d", "haylen-view3d/haylen-post3d/bloom"}) {
        EXPECT_NE(std::ranges::find(groups, group), groups.end()) << group;
    }

    EXPECT_EQ(groups.back(), "haylen-screen");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A view fills the grid of its fog in one compute pass of two dispatches, and only a volumetric fog that scatters light takes one, in the light of the view and never in a debug view.
TEST_F(Renderer3DTest, FillsTheGridOfAFogOnlyWhereItsLightShows) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true}));
    lighting3d::Fog3D fog = lighting3d::Fog3D::create({.scattering = 1.0F});
    world->setFog(fog);
    renderWorldEachFrame();
    fixture.frames(3);
    const int plain = getGpu().getLastFrame().computePasses;

    // clang-format off
    const auto countAdded = [this, plain] {
        fixture.frames(3);
        return getGpu().getLastFrame().computePasses - plain;
    };
    // clang-format on
    lighting3d::Fog3D::Options options = fog.getOptions();
    options.volumetric = true;
    fog.setOptions(options);

    // A view that already draws keeps its plain fog until the workers compiled the programs of the grid.
    ASSERT_TRUE(fixture.frameUntil([this, plain] { return getGpu().getLastFrame().computePasses != plain; }));
    EXPECT_EQ(countAdded(), 1);

    options.scattering = 0.0F;
    fog.setOptions(options);
    EXPECT_EQ(countAdded(), 0);

    options.scattering = 0.5F;
    fog.setOptions(options);
    getRenderer().setDebugView(DebugView3D::Depth);
    EXPECT_EQ(countAdded(), 0);
    getRenderer().setDebugView(DebugView3D::None);
    EXPECT_EQ(countAdded(), 1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The percentage-closer soft shadows and the variance filters draw the lit surfaces through programs of their own, whose blocks and images match what the view binds, the tiles of the soft shadows build the pyramids of their depths together in four passes, and the tiles of the variance filters draw their moments, blur them across and blur them down into the atlas of the moments, three passes each, which the atlas keeps too.
TEST_F(Renderer3DTest, DrawsSoftShadowsThroughProgramsOfTheirOwn) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const LightInstance3D sun = world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true, .shadowFilter = lighting3d::Light3D::ShadowFilter::Pcss});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .castsShadows = true, .shadowFilter = lighting3d::Light3D::ShadowFilter::Vsm}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {1.0F, 2.0F, 0.0F}, .castsShadows = true, .shadowFilter = lighting3d::Light3D::ShadowFilter::Evsm}));
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 11U);
    const std::size_t passes = getGpu().getLastFrame().passes.size();

    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 4U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 7U);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), passes - 21);

    // A sun of the variance filter draws the moments of its cascades in every frame, in place of their depths, while the tiles of the other lights stay.
    lighting3d::Light3D options = world->getLight(sun);
    options.shadowFilter = lighting3d::Light3D::ShadowFilter::Vsm;
    world->setLight(sun, options);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 4U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 7U);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), passes - 21 - 5 + 12);
}

// A light that names no cascades takes those of the quality, in the frame after the change, and one that names them keeps them. A quality of another filter waits for the programs of the views, a later change takes its place, and one whose owner ends first changes nothing.
TEST_F(Renderer3DTest, ChangesTheQualityWhileItsViewsDrawOn) {
    static_cast<void>(addAt({}, Material3D::create()));
    const LightInstance3D sun = world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true});
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 4U);

    std::vector<bool> answers;
    // clang-format off
    const auto answer = [&answers](bool applied) {
        answers.push_back(applied);
    };
    // clang-format on
    getRenderer().setQuality(Quality3D::getPreset(Quality3D::Preset::Medium), answer);
    fixture.frames(1);
    EXPECT_EQ(answers, std::vector<bool>{true});
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 3U);
    lighting3d::Light3D options = world->getLight(sun);
    options.shadowCascades = 2;
    world->setLight(sun, options);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 2U);

    Quality3D soft = getRenderer().getQuality();
    soft.shadows.filter = lighting3d::Light3D::ShadowFilter::Vsm;
    getRenderer().setQuality(soft, answer);
    soft.shadows.filter = lighting3d::Light3D::ShadowFilter::Pcss;
    getRenderer().setQuality(soft, answer);
    EXPECT_EQ(answers, (std::vector<bool>{true, false}));
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isChangingQuality(); }));
    EXPECT_EQ(answers, (std::vector<bool>{true, false, true}));
    EXPECT_EQ(getRenderer().getQuality(), soft);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();

    core::LifetimeSource owner;
    getRenderer().setQuality(Quality3D::getPreset(Quality3D::Preset::Low), answer, owner.getLifetime());
    owner.end();
    fixture.frames(1);
    EXPECT_FALSE(getRenderer().isChangingQuality());
    EXPECT_EQ(getRenderer().getQuality(), soft);
    EXPECT_EQ(answers.size(), 3U);
}

// A device that samples no depth image, or whose draws break their comparisons when they also read depths, draws the lights of 3D without shadows and says why in the log once.
TEST(Renderer3DDeviceTest, DrawsWithoutShadowsWhereTheDeviceSamplesNoDepthOrBreaksItsComparisons) {
    for (const bool samples : {false, true}) {
        // clang-format off
        const auto makeDevice = [samples] {
            gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
            capabilities.depthReadsBesideComparisons = !samples;
            for (const gpu::Device::PixelFormat format : {gpu::Device::PixelFormat::Depth16, gpu::Device::PixelFormat::Depth32Float, gpu::Device::PixelFormat::Depth24Stencil8, gpu::Device::PixelFormat::Depth32FloatStencil8}) {
                capabilities.getFormat(format).sample = samples;
            }

            return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
        };
        // clang-format on
        test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        ASSERT_TRUE(fixture.readShaders3D());
        std::vector<std::string> warnings;
        // clang-format off
        test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
            if (level == core::Log::Level::Warning) {
                warnings.emplace_back(line);
            }
        });
        // clang-format on

        MeshData3D data;
        data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
        const Mesh3D mesh = Mesh3D::create(fixture.engine().getGraphics(), data);
        const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
        static_cast<void>(world->add({.mesh = mesh, .materials = {Material3D::create()}}));
        static_cast<void>(world->addLight({.castsShadows = true}));
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 10.0F};
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &camera](core::Engine& engine) {
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
        fixture.frames(3);
        listener.stop();

        const auto& device = dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
        EXPECT_EQ(device.getLastFrame().passes.size(), 3U) << samples;
        const std::string_view reason = samples ? "breaks the comparisons of the shadow maps" : "draws into no depth image that it also samples";
        EXPECT_EQ(std::ranges::count_if(warnings, [reason](const std::string& line) { return line.find(reason) != std::string::npos && line.find("cast no shadows") != std::string::npos; }), 1) << samples;
    }
}

// A device with compute lists the lights of the clusters of a view in three dispatches of the frame whose lights moved, and a device without compute writes the words that the CPU listed instead.
TEST(Renderer3DDeviceTest, ListsTheLightsOfClustersByComputeWhereTheDeviceRunsIt) {
    for (const bool computes : {true, false}) {
        // clang-format off
        const auto makeDevice = [computes] {
            gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
            capabilities.compute = computes;
            return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
        };
        // clang-format on
        test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        ASSERT_TRUE(fixture.readShaders3D());

        MeshData3D data;
        data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
        const Mesh3D mesh = Mesh3D::create(fixture.engine().getGraphics(), data);
        const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
        static_cast<void>(world->add({.mesh = mesh, .materials = {Material3D::create()}}));
        const LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.0F, 1.0F}, .range = 2.0F});
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {1.0F, 0.0F, 1.0F}, .range = 2.0F}));
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 10.0F};
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &camera](core::Engine& engine) {
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
        fixture.frames(3);
        const auto& device = dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
        EXPECT_EQ(device.getLastFrame().dispatches, 0) << computes;

        world->setLight(lamp, {.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.5F, 1.0F}, .range = 2.0F});
        fixture.frames(1);
        EXPECT_EQ(device.getLastFrame().computePasses, computes ? 1 : 0);
        EXPECT_EQ(device.getLastFrame().dispatches, computes ? 3 : 0);
        EXPECT_EQ(fixture.engine().getError(), nullptr) << computes;
    }
}

// While the compute programs of views compile in the background, a view lists its lights on the CPU and draws every copy of a batch, which leaves its image whole, and it waits only for the shadows of a caster that a program bends and for a cloud of splats that programs order, which nothing else makes. Once the programs compiled, every one of them runs.
TEST(Renderer3DDeviceTest, DrawsWithoutTheComputeProgramsThatStillCompile) {
    struct Case {
        std::string_view name;
        std::function<void(core::Engine&, RenderWorld3D&)> fill;
        bool waits = false;
        std::size_t testedCopies = 0;
    };

    MeshData3D triangle;
    triangle.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    triangle.indices = {0, 1, 2};
    // clang-format off
    const std::array<Case, 4> cases{{
        {"lights", [&](core::Engine& engine, RenderWorld3D& world) {
            static_cast<void>(world.add({.mesh = Mesh3D::create(engine.getGraphics(), triangle), .materials = {Material3D::create()}}));
            static_cast<void>(world.addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.0F, 1.0F}, .range = 2.0F}));
        }},
        {"copies", [&](core::Engine& engine, RenderWorld3D& world) {
            const std::vector<math::Mat4> copies(1000, math::Mat4::identity());
            world.setBatch(world.add({.mesh = Mesh3D::create(engine.getGraphics(), triangle), .materials = {Material3D::create()}}), copies);
        }, false, 1000},
        {"figure", [&](core::Engine& engine, RenderWorld3D& world) {
            MeshData3D data = triangle;
            data.joints.assign(3, {0, 0, 0, 0});
            data.weights.assign(3, {1.0F, 0.0F, 0.0F, 0.0F});
            static_cast<void>(world.add({.mesh = Mesh3D::create(engine.getGraphics(), data), .materials = {Material3D::create()}}));
            static_cast<void>(world.addLight({.direction = {0.0F, 0.0F, -1.0F}, .castsShadows = true}));
        }, true},
        {"splats", [](core::Engine& engine, RenderWorld3D& world) {
            SplatData3D data;
            data.positions = {{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}};
            data.rotations.assign(2, math::Quat::identity());
            data.scales.assign(2, {0.1F, 0.1F, 0.1F});
            data.opacities = {1.0F, 1.0F};
            data.harmonics = {{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
            const Splats3D splats = Splats3D::create(engine.getGraphics(), data);
            world.setSplats(world.add({.mesh = splats.getMesh(), .materials = {splats.getMaterial()}}), splats);
        }, true},
    }};
    // clang-format on
    for (const Case& tried : cases) {
        SCOPED_TRACE(tried.name);
        test::EngineFixture fixture;
        ASSERT_TRUE(fixture.readPackages3D());
        gpu::NullDevice& device = fixture.device().getGpu();
        device.holdComputePipelines(true);
        const auto world = std::make_shared<RenderWorld3D>();
        tried.fill(fixture.engine(), *world);
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 5.0F};
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
        const Renderer3D& renderer = fixture.engine().getService<Renderer3D>();
        for (int frame = 0; frame < 4; ++frame) {
            fixture.frames(1);
            EXPECT_EQ(device.getLastFrame().dispatches, 0);
        }

        EXPECT_EQ(renderer.isCompilingPipelines(), tried.waits);
        EXPECT_EQ(fixture.engine().isFrameComplete(), !tried.waits);

        device.holdComputePipelines(false);

        // The camera moves in every frame, so the lights of its clusters list again and the cloud orders again.
        // clang-format off
        EXPECT_TRUE(fixture.frameUntil([&] {
            camera.position.x += 0.01F;
            return device.getLastFrame().dispatches > 0 && fixture.engine().isFrameComplete() && renderer.getStats().testedCopies == tried.testedCopies;
        }));
        // clang-format on
        EXPECT_EQ(fixture.engine().getError(), nullptr);
    }
}

// A device of extended range takes the views on the screen to the headroom of the display of the window, which reaches the output of each view as its peak, and the renderer refuses a headroom below the white of standard content.
TEST(Renderer3DDeviceTest, MapsTheLightOfViewsOnTheScreenToTheHeadroomOfTheDisplay) {
    // clang-format off
    const auto makeDevice = [] {
        auto device = std::make_unique<gpu::NullDevice>(gpu::Language::None, gpu::NullDevice::getDefaultCapabilities());
        device->setExtendedRange(true);
        return device;
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    fixture.device().setDisplays({{.id = "bright", .name = "Bright", .bounds = {0.0F, 0.0F, 1280.0F, 720.0F}, .workArea = {0.0F, 0.0F, 1280.0F, 720.0F}, .headroom = 4.0F, .primary = true}});
    fixture.engine().handleEvent({.type = platform::Event::Type::DisplaysChanged});
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data), .materials = {Material3D::create()}}));
    Camera3D camera;
    camera.position = {0.0F, 0.0F, 10.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &camera](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    // clang-format on
    auto& device = dynamic_cast<gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
    device.setRecordingDraws(true);
    fixture.frames(3);

    // The block of the output, at the slot 0, holds twenty rows of four floats, and the peak is the first float of its last row.
    constexpr std::size_t kOutputFloats = 80;
    std::vector<float> peaks;
    for (const gpu::NullDevice::DrawRecord& draw : device.getLastDraws()) {
        for (const auto& [slot, bytes] : draw.uniforms) {
            if (slot == 0 && bytes.size() == kOutputFloats * sizeof(float)) {
                float peak = 0.0F;
                std::memcpy(&peak, bytes.data() + (kOutputFloats - 4) * sizeof(float), sizeof(float));
                peaks.push_back(peak);
            }
        }
    }

    EXPECT_EQ(peaks, std::vector<float>{4.0F});
    Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    EXPECT_THROW(renderer.setScreenHeadroom(0.5F), std::invalid_argument);
}

// A device of Display P3 has the views on the screen fit their light into that gamut and write it as colors of sRGB that continue below 0, which the output of each view reads from the encoding of its output space and the gamut of its display, and the renderer refuses a screen of linear colors.
TEST(Renderer3DDeviceTest, FitsTheLightOfViewsOnTheScreenIntoTheGamutOfDisplayP3) {
    // clang-format off
    const auto makeDevice = [] {
        auto device = std::make_unique<gpu::NullDevice>(gpu::Language::None, gpu::NullDevice::getDefaultCapabilities());
        device->setDisplayP3(true);
        return device;
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data), .materials = {Material3D::create()}}));
    Camera3D camera;
    camera.position = {0.0F, 0.0F, 10.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &camera](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    // clang-format on
    auto& device = dynamic_cast<gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
    device.setRecordingDraws(true);
    fixture.frames(3);

    // The block of the output holds twenty rows of four floats: the encoding is the last float of its eighteenth row and the gamut the second float of its last row.
    constexpr std::size_t kOutputFloats = 80;
    constexpr std::size_t kEncoding = 71;
    constexpr std::size_t kGamut = 77;
    std::vector<std::pair<float, float>> outputs;
    for (const gpu::NullDevice::DrawRecord& draw : device.getLastDraws()) {
        for (const auto& [slot, bytes] : draw.uniforms) {
            if (slot == 0 && bytes.size() == kOutputFloats * sizeof(float)) {
                std::pair<float, float> read{};
                std::memcpy(&read.first, bytes.data() + kEncoding * sizeof(float), sizeof(float));
                std::memcpy(&read.second, bytes.data() + kGamut * sizeof(float), sizeof(float));
                outputs.push_back(read);
            }
        }
    }

    EXPECT_EQ(outputs, (std::vector<std::pair<float, float>>{{2.0F, 1.0F}}));
    Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    EXPECT_THROW(renderer.setScreenColorSpace(graphics::Texture::ColorSpace::Linear), std::invalid_argument);
}

// A device that filters no image of half floats draws the soft shadows and those of the variance filters with the percentage-closer filter and says so in the log once.
TEST(Renderer3DDeviceTest, FiltersSoftShadowsWithPcfWhereTheDeviceFiltersNoHalfFloats) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float).filter = false;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    });
    // clang-format on

    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    const Mesh3D mesh = Mesh3D::create(fixture.engine().getGraphics(), data);
    const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    static_cast<void>(world->add({.mesh = mesh, .materials = {Material3D::create()}}));
    for (const lighting3d::Light3D::ShadowFilter filter : {lighting3d::Light3D::ShadowFilter::Vsm, lighting3d::Light3D::ShadowFilter::Pcss}) {
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .castsShadows = true, .shadowFilter = filter}));
    }

    Camera3D camera;
    camera.position = {0.0F, 0.0F, 10.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &camera](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    // clang-format on
    fixture.frames(1);
    listener.stop();

    // The two tiles draw their depths into the atlas in one pass, with no passes of moments or of pyramids.
    const auto& device = dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
    const gpu::NullDevice::FrameRecord& frame = device.getLastFrame();
    ASSERT_FALSE(frame.passes.empty());
    EXPECT_EQ(frame.passes[0].draws, 4);
    EXPECT_EQ(fixture.engine().getService<graphics3d::Renderer3D>().getStats().shadowTiles, 2U);
    EXPECT_EQ(std::ranges::count_if(warnings, [](const std::string& line) { return line.find("\"pcss\", \"vsm\" and \"evsm\"") != std::string::npos; }), 1);
    const std::span<const Degradation3D> degraded = fixture.engine().getService<graphics3d::Renderer3D>().getDegradations();
    const auto filtered = std::ranges::find(degraded, Degradation3D::Kind::ShadowFilter, &Degradation3D::kind);
    ASSERT_NE(filtered, degraded.end());
    EXPECT_EQ(filtered->count, 2U);
}

TEST_F(Renderer3DTest, DrawsIntoTheCaptureThatIsOpen) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(64, 32);
    // clang-format off
    drawEachFrame([this, &target](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        getRenderer().render(world, camera);
        engine.getFrameComposer().endCapture();
    });
    // clang-format on
    fixture.frames(1);

    // The view draws its samples and resolves them into its image, the capture takes it, and the screen draws nothing of it.
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 4U);
    EXPECT_EQ(frame.passes[0].draws, 1);
    EXPECT_EQ(frame.passes[1].draws, 1);
    EXPECT_FALSE(frame.passes[2].swapchain);
    EXPECT_EQ(frame.passes[2].draws, 1);
    EXPECT_TRUE(frame.passes[3].swapchain);
    EXPECT_EQ(frame.passes[3].draws, 0);
}

TEST_F(Renderer3DTest, RefusesViewsOutsideTheFrameAndCamerasThatCannotDraw) {
    EXPECT_THROW(getRenderer().render(world, camera), std::logic_error);

    Camera3D flat = camera;
    flat.fieldOfView = 0.0F;
    Camera3D flatEyes = camera;
    flatEyes.projection = Camera3D::Projection::Orthographic;
    flatEyes.stereo = Camera3D::Stereo{};
    std::vector<std::string> errors;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(nullptr, camera);
        } catch (const std::invalid_argument& error) {
            errors.emplace_back(error.what());
        }

        try {
            getRenderer().render(world, flat);
        } catch (const std::invalid_argument& error) {
            errors.emplace_back(error.what());
        }

        try {
            getRenderer().render(world, flatEyes);
        } catch (const std::invalid_argument& error) {
            errors.emplace_back(error.what());
        }
    });
    // clang-format on
    fixture.frames(1);

    EXPECT_EQ(errors.size(), 3U);
    EXPECT_EQ(getRenderer().getStats().views, 0U);
    ASSERT_EQ(getGpu().getLastFrame().passes.size(), 1U);
}

// A stereo camera draws a view for each eye, each into an image of its own that covers its part of the screen.
TEST_F(Renderer3DTest, DrawsAViewForEachEyeOfAStereoCamera) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    camera.stereo = Camera3D::Stereo{.layout = Camera3D::StereoLayout::InterlacedLines};
    renderWorldEachFrame();
    fixture.frames(2);

    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 5U);
    EXPECT_TRUE(frame.passes[4].swapchain);
    EXPECT_EQ(frame.passes[4].draws, 2);
    EXPECT_EQ(getRenderer().getStats().views, 2U);
}

// Behind the lenses of a phone viewer each eye draws into an image of its own, which the screen shows bent against its lens, and the images keep from frame to frame.
TEST_F(Renderer3DTest, DrawsTheEyesOfAPhoneViewerBehindItsLenses) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    camera.stereo = Camera3D::Stereo{.layout = Camera3D::StereoLayout::Lenses};
    renderWorldEachFrame();
    fixture.frames(2);

    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 7U);
    // Each eye draws its view and resolves it, and its picture then reaches the image that its lens shows.
    EXPECT_EQ(frame.passes[2].draws, 1);
    EXPECT_EQ(frame.passes[5].draws, 1);
    EXPECT_TRUE(frame.passes[6].swapchain);
    EXPECT_EQ(frame.passes[6].draws, 2);
    EXPECT_EQ(getRenderer().getStats().views, 2U);
}

// Depth is reversed in a buffer of floats where clip space runs from 0 to 1, and views draw in half floats where the device blends them. One engine runs at a time, so each device gets an engine of its own in turn.
TEST(Renderer3DDeviceTest, FollowsTheDepthAndFormatsOfTheDevice) {
    {
        test::EngineFixture standard;
        const Renderer3D& renderer = standard.engine().getService<graphics3d::Renderer3D>();
        EXPECT_EQ(renderer.getDefaultSamples(), 4);
        EXPECT_TRUE(renderer.getDepthConvention().reversedDepth);
        EXPECT_EQ(renderer.getColorFormat(), gpu::Device::PixelFormat::Rgba16Float);
        EXPECT_EQ(renderer.getDepthFormat(), gpu::Device::PixelFormat::Depth32Float);
    }

    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.depthRange = math::Mat4::DepthRange::NegativeOneToOne;
        capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float).blend = false;
        capabilities.getFormat(gpu::Device::PixelFormat::Depth32Float).render = false;
        capabilities.getFormat(gpu::Device::PixelFormat::Depth24Stencil8).sampleCounts = 1 | 2;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    test::EngineFixture limited({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    Renderer3D& renderer = limited.engine().getService<graphics3d::Renderer3D>();
    EXPECT_FALSE(renderer.getDepthConvention().reversedDepth);
    EXPECT_EQ(renderer.getDepthConvention().depthRange, math::Mat4::DepthRange::NegativeOneToOne);
    EXPECT_EQ(renderer.getColorFormat(), gpu::Device::PixelFormat::Rgba8Srgb);
    EXPECT_EQ(renderer.getDepthFormat(), gpu::Device::PixelFormat::Depth24Stencil8);
    EXPECT_EQ(renderer.getDefaultSamples(), 2);

    // A count past the most that the device draws takes the most.
    renderer.setQuality({.samples = 8});
    limited.frames(1);
    EXPECT_EQ(renderer.getDefaultSamples(), 2);
}

// A camera that names no samples follows those of the quality, also once it drew, and one that names them keeps them. A view of several samples resolves them in a pass of its own.
TEST_F(Renderer3DTest, FollowsTheSamplesOfTheQualityWithACameraThatNamesNone) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(64, 32);
    // clang-format off
    drawEachFrame([this, &target](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        getRenderer().render(world, camera);
        engine.getFrameComposer().endCapture();
    });
    // clang-format on
    fixture.frames(1);
    const std::size_t several = getGpu().getLastFrame().passes.size();
    EXPECT_EQ(getRenderer().getDefaultSamples(), 4);

    getRenderer().setQuality({.samples = 1});
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), several - 1);
    EXPECT_EQ(getRenderer().getDefaultSamples(), 1);

    camera.samples = 4;
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), several);
}

// A view draws with the samples of its camera, or those of the quality, and a camera asks only for counts of samples that exist.
TEST_F(Renderer3DTest, DrawsWithTheSamplesOfTheCameraWhereTheDeviceDrawsThem) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);

    camera.samples = 1;
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);

    camera.samples = 3;
    std::vector<std::string> errors;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            errors.emplace_back(error.what());
        }
    });
    // clang-format on
    fixture.frames(1);
    ASSERT_EQ(errors.size(), 1U);
    EXPECT_EQ(errors[0], "The samples of a camera must be 1, 2, 4 or 8.");
}

// A camera draws its light into half floats, packed floats or 8 bits, and a view of 8 bits clears to its clear color compressed as its light, a white of 1 to a half, while a format for anything but light raises.
TEST_F(Renderer3DTest, DrawsTheLightOfAViewIntoTheColorFormatOfItsCamera) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    std::vector<std::string> errors;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            errors.emplace_back(error.what());
        }
    });
    // clang-format on
    for (const gpu::Device::PixelFormat format : {gpu::Device::PixelFormat::Rgba16Float, gpu::Device::PixelFormat::Rg11B10Float}) {
        camera.colorFormat = format;
        fixture.frames(1);
        EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
    }

    camera.clearColor = math::Color::white();
    fixture.frames(1);
    EXPECT_FLOAT_EQ(getGpu().getLastFrame().passes[0].clear.r, 1.0F);

    camera.colorFormat = gpu::Device::PixelFormat::Rgba8Srgb;
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
    EXPECT_FLOAT_EQ(getGpu().getLastFrame().passes[0].clear.r, 0.5F);
    EXPECT_FLOAT_EQ(getGpu().getLastFrame().passes[0].clear.a, 1.0F);

    camera.colorFormat = gpu::Device::PixelFormat::R8;
    fixture.frames(1);
    ASSERT_EQ(errors.size(), 1U);
    EXPECT_EQ(errors[0], "A camera draws its light into \"rgba16Float\", \"rg11B10Float\" or \"rgba8Srgb\", not into \"r8\".");
}

// On the portable tier the stream of a draw of many instances holds their records, which the vertex stage reads as attributes, so a record that changes reaches both the buffer of the world and the stream, while the lights of the view reach a data image of their own.
TEST(Renderer3DDeviceTest, SendsTheRecordsOfTheRunsOnThePortableTier) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.maxVertexStorageBuffers = 0;
        capabilities.maxFragmentStorageBuffers = 0;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    ASSERT_EQ(renderer.getTier(), Tier3D::Portable);

    MeshData3D data;
    data.positions = {{-0.1F, -0.1F, 0.0F}, {0.1F, -0.1F, 0.0F}, {0.0F, 0.1F, 0.0F}};
    data.normals.assign(3, math::Vec3{0.0F, 0.0F, 1.0F});
    data.indices = {0, 1, 2};
    const Mesh3D mesh = Mesh3D::create(fixture.engine().getGraphics(), data);
    const Material3D material = Material3D::create();
    const auto world = std::make_shared<RenderWorld3D>();
    std::vector<MeshInstance3D> instances;
    for (int index = 0; index < 10; ++index) {
        const math::Vec3 place{static_cast<float>(index) * 0.2F - 1.0F, 0.0F, 0.0F};
        instances.push_back(world->add({.mesh = mesh, .materials = {material}, .transform = math::Mat4::compose(place, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.0F, 1.0F}, .range = 4.0F}));
    Camera3D camera;
    camera.position = {0.0F, 0.0F, 4.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(renderer.getStats().uploadedBytes, 20 * Renderer3D::kInstanceRecordSize + Renderer3D::kLightsBlockSize + Renderer3D::kLightRecordSize);

    world->setTint(instances[5], math::Color::black());
    fixture.frames(1);
    EXPECT_EQ(renderer.getStats().uploadedBytes, 2 * Renderer3D::kInstanceRecordSize);
}

// A live grid of light probes on a device that traces no rays captures its world until the light settled, and then a frame draws no face, asks for no other frame and allocates nothing. A change of a light, an instance or a material in its reach starts the captures again, and one that no capture sees does not.
TEST(Renderer3DDeviceTest, RestsTheCapturesOfALiveGridWhileItsWorldHoldsStill) {
    struct Case {
        std::string_view name;
        std::function<void()> change;
        bool captures = true;
    };

    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.maxVertexStorageBuffers = 0;
        capabilities.maxFragmentStorageBuffers = 0;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    const auto placeAt = [](float x) { return math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}); };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    ASSERT_EQ(renderer.getTier(), Tier3D::Portable);

    MeshData3D data;
    data.positions = {{-0.1F, -0.1F, 0.0F}, {0.1F, -0.1F, 0.0F}, {0.0F, 0.1F, 0.0F}};
    data.normals.assign(3, math::Vec3{0.0F, 0.0F, 1.0F});
    data.indices = {0, 1, 2};
    const Mesh3D mesh = Mesh3D::create(fixture.engine().getGraphics(), data);
    Material3D material = Material3D::create();
    const auto world = std::make_shared<RenderWorld3D>();
    const MeshInstance3D door = world->add({.mesh = mesh, .materials = {material}});
    const MeshInstance3D tower = world->add({.mesh = mesh, .materials = {Material3D::create()}, .transform = placeAt(100.0F)});
    const MeshInstance3D player = world->add({.mesh = mesh, .materials = {Material3D::create()}, .layers = 2});
    const MeshInstance3D crate = world->add({.mesh = mesh, .materials = {Material3D::create()}});
    const MeshInstance3D shelf = world->add({.mesh = mesh, .materials = {Material3D::create()}});
    Mesh3D sail = Mesh3D::create(fixture.engine().getGraphics(), data, {.dynamic = true});
    static_cast<void>(world->add({.mesh = sail, .materials = {Material3D::create()}, .transform = placeAt(30.0F)}));
    lighting3d::Light3D lamp{.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.0F, 1.0F}, .range = 4.0F};
    const LightInstance3D light = world->addLight(lamp);

    Camera3D camera;
    camera.position = {0.0F, 0.0F, 4.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    const auto countFacesToRest = [&] {
        std::size_t faces = 0;
        EXPECT_TRUE(fixture.frameUntil([&] {
            faces += renderer.getStats().lightProbeFaces;
            return !renderer.isCapturingProbes();
        }));
        return faces;
    };

    // The first cases change instances that stood in the world before the grid joined it, each for the first time.
    const std::array<Case, 8> cases{
        Case{.name = "A material that changes", .change = [&] {
            Material3D::Options options = material.getOptions();
            options.baseColor = math::Color::black();
            material.setOptions(options);
        }},
        Case{.name = "An instance that leaves the reach of the grid", .change = [&] { world->setTransform(crate, placeAt(200.0F)); }},
        Case{.name = "An instance that takes another mesh", .change = [&] { world->setMesh(shelf, Mesh3D::create(fixture.engine().getGraphics(), data)); }},
        Case{.name = "A mesh that grows into the reach of the grid", .change = [&] {
            MeshData3D grown = data;
            grown.positions = {{-25.0F, -0.1F, 0.0F}, {25.0F, -0.1F, 0.0F}, {0.0F, 0.1F, 0.0F}};
            sail.updateVertices(fixture.engine().getGraphics(), grown, 0);
            sail.setBounds({.min = {-25.0F, -0.1F, 0.0F}, .max = {25.0F, 0.1F, 0.0F}});
        }},
        Case{.name = "A lamp that moves", .change = [&] {
            lamp.position = {0.5F, 0.0F, 1.0F};
            world->setLight(light, lamp);
        }},
        Case{.name = "A door that opens", .change = [&] { world->setTransform(door, placeAt(0.5F)); }},
        Case{.name = "An instance past the far plane", .change = [&] { world->setTransform(tower, placeAt(101.0F)); }, .captures = false},
        Case{.name = "An instance on a layer that no capture draws", .change = [&] { world->setTransform(player, placeAt(0.5F)); }, .captures = false},
    };
    // clang-format on

    // The world draws before the grid joins it, so the renderer took the changes of its instances long before.
    fixture.frames(4);
    ASSERT_FALSE(renderer.isCapturingProbes());
    static_cast<void>(world->addLightProbeGrid({.size = {2.0F, 2.0F, 2.0F}, .counts = {2, 2, 2}, .resolution = 8, .update = lighting3d::LightProbeGrid3D::Update::Live, .probesPerFrame = 8, .captureLayers = 1, .farPlane = 10.0F}));
    ASSERT_TRUE(fixture.frameUntil([&renderer] { return renderer.isCapturingProbes(); }));
    EXPECT_GT(countFacesToRest(), 0U);
    fixture.frames(4);
    {
        const test::AllocationTracker still;
        fixture.frames(4);
        EXPECT_EQ(still.getTotal(), 0U);
    }

    for (const Case& current : cases) {
        SCOPED_TRACE(current.name);
        ASSERT_FALSE(renderer.isCapturingProbes());
        current.change();
        fixture.frames(1);
        EXPECT_EQ(renderer.isCapturingProbes(), current.captures);
        EXPECT_EQ(countFacesToRest() > 0, current.captures);
    }

    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// On the portable tier the records of the lights and the words of their clusters share one data image, which takes the rows that changed in one region a frame, also when the records fill more than one row of it.
TEST(Renderer3DDeviceTest, WritesTheLightsOfAViewInOneRegionOnThePortableTier) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.maxVertexStorageBuffers = 0;
        capabilities.maxFragmentStorageBuffers = 0;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    ASSERT_EQ(renderer.getTier(), Tier3D::Portable);

    MeshData3D data;
    data.positions = {{-0.1F, -0.1F, 0.0F}, {0.1F, -0.1F, 0.0F}, {0.0F, 0.1F, 0.0F}};
    data.normals.assign(3, math::Vec3{0.0F, 0.0F, 1.0F});
    data.indices = {0, 1, 2};
    const auto world = std::make_shared<RenderWorld3D>();
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data), .materials = {Material3D::create()}}));
    constexpr int kLights = 300;
    std::vector<LightInstance3D> lights;
    for (int index = 0; index < kLights; ++index) {
        const float x = static_cast<float>(index % 20) * 0.1F - 1.0F;
        const float y = static_cast<float>(index / 20) * 0.1F - 0.75F;
        lights.push_back(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {x, y, 0.5F}, .range = 1.0F}));
    }

    Camera3D camera;
    camera.position = {0.0F, 0.0F, 4.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(renderer.getStats().uploadedBytes, Renderer3D::kInstanceRecordSize + Renderer3D::kLightsBlockSize + kLights * Renderer3D::kLightRecordSize);

    // A light that moves changes its record and the lists of the clusters it reaches, which go up again in the next frame.
    world->setLight(lights[0], {.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.0F, 0.6F}, .range = 1.0F});
    fixture.frames(1);
    EXPECT_GE(renderer.getStats().uploadedBytes, kLights * Renderer3D::kLightRecordSize);
}

// A device whose buffers serve no storage, as WebGL2 and OpenGL ES 3.0 do, puts the renderer on the portable tier, where the ambient occlusion measures by the points of the hemisphere without a denoiser and the global illumination of the screen falls back to the light of the sky, which the log says once.
TEST(Renderer3DDeviceTest, RunsTheEffectsOfThePortableTierWhereBuffersServeNoStorage) {
    gpu::NullDevice* device = nullptr;
    // clang-format off
    const auto makeDevice = [&device] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.maxVertexStorageBuffers = 0;
        capabilities.maxFragmentStorageBuffers = 0;
        auto made = std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
        device = made.get();
        return made;
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    });
    // clang-format on
    Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    EXPECT_EQ(renderer.getTier(), Tier3D::Portable);

    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2};
    const auto world = std::make_shared<RenderWorld3D>();
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data), .materials = {Material3D::create()}}));
    Camera3D camera;
    camera.position = {0.0F, 0.0F, 4.0F};
    camera.samples = 1;
    camera.effects = {"ambientOcclusion"};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    // clang-format on
    fixture.frames(1);

    // The view draws its G-buffer, its depth and normals at half the size, the points of the hemisphere from those, their blur at the same size, the join of the blur into the occlusion image and its surfaces, and the screen draws it.
    ASSERT_NE(device, nullptr);
    std::vector<std::string> passes;
    for (const gpu::NullDevice::PassRecord& pass : device->getLastFrame().passes) {
        passes.push_back(pass.label);
    }
    EXPECT_EQ(passes, (std::vector<std::string>{"haylen-gbuffer3d-pass", "haylen-occlusion3d-halves-pass", "haylen-occlusion3d-pass", "haylen-occlusion3d-blur-pass", "haylen-occlusion3d-upsample-pass", "haylen-view3d-pass", "haylen-swapchain"}));
    EXPECT_TRUE(warnings.empty());

    camera.effects = {"screenGlobalIllumination"};
    fixture.frames(3);
    ASSERT_EQ(warnings.size(), 1U);
    EXPECT_TRUE(warnings[0].ends_with("The effect of 3D views \"screenGlobalIllumination\" runs another way on this device. The portable tier of the 3D renderer traces no global illumination of the screen, so surfaces take the indirect light of the sky, the ambient and hemisphere lights, alone.")) << warnings[0];
}

// A device that blends no half floats draws the views of cameras without a color format into 8 bits, which the log says once, and a camera that asks for half floats there raises.
TEST(Renderer3DDeviceTest, DrawsViewsIntoEightBitsWhereTheDeviceBlendsNoHalfFloats) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float).blend = false;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    std::vector<std::string> notes;
    // clang-format off
    test::LogListener listener([&notes](core::Log::Level, std::string_view line) {
        notes.emplace_back(line);
    });
    // clang-format on

    const auto world = std::make_shared<RenderWorld3D>();
    Camera3D plain;
    Camera3D floats;
    floats.colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    std::vector<std::string> errors;
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        Renderer3D& renderer = engine.getService<graphics3d::Renderer3D>();
        renderer.render(world, plain);
        try {
            renderer.render(world, floats);
        } catch (const std::invalid_argument& error) {
            errors.emplace_back(error.what());
        }
    }));
    // clang-format on
    fixture.frames(2);
    listener.stop();

    EXPECT_EQ(std::ranges::count_if(notes, [](const std::string& line) { return line.find("so 3D views keep their light in 8 bits") != std::string::npos; }), 1);
    ASSERT_EQ(errors.size(), 2U);
    EXPECT_EQ(errors[0], "This device draws no 3D views into \"rgba16Float\". Leave the color format of the camera unset for the format the device draws, \"rgba8Srgb\".");
}

// A view with a depth prepass draws its surfaces twice, once for their depth and once lit, while on a device that loses the depth that a draw without color writes from its fragment stage, a view with logarithmic depth, which writes its depth there, draws them once without the prepass, which the log says once, and a view with the depth of clip space keeps its prepass, as an orthographic view does whose camera asks for logarithmic depth, since it keeps the depth of clip space.
TEST(Renderer3DDeviceTest, SkipsTheDepthPrepassOfLogarithmicDepthWhereTheDeviceLosesTheDepthOfDrawsWithoutColor) {
    for (const bool keeps : {true, false}) {
        // clang-format off
        const auto makeDevice = [keeps] {
            gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
            capabilities.colorlessFragmentDepth = keeps;
            return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
        };
        // clang-format on
        test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        ASSERT_TRUE(fixture.readShaders3D());
        std::vector<std::string> notes;
        // clang-format off
        test::LogListener listener([&notes](core::Log::Level, std::string_view line) {
            notes.emplace_back(line);
        });
        // clang-format on

        MeshData3D data;
        data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
        const Mesh3D mesh = Mesh3D::create(fixture.engine().getGraphics(), data);
        const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
        static_cast<void>(world->add({.mesh = mesh, .materials = {Material3D::create()}}));
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 10.0F};
        camera.depthPrepass = true;
        camera.logarithmicDepth = true;
        camera.farPlane = 100.0F;
        camera.samples = 1;
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &camera](core::Engine& engine) {
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
        fixture.frames(3);
        const auto& device = dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
        EXPECT_EQ(device.getLastFrame().passes[0].draws, keeps ? 2 : 1);

        camera.logarithmicDepth = false;
        fixture.frames(2);
        EXPECT_EQ(device.getLastFrame().passes[0].draws, 2);

        camera.logarithmicDepth = true;
        camera.projection = Camera3D::Projection::Orthographic;
        fixture.frames(2);
        listener.stop();
        EXPECT_EQ(device.getLastFrame().passes[0].draws, 2);
        const auto skipped = std::ranges::count_if(notes, [](const std::string& line) { return line.find("without their depth prepass") != std::string::npos; });
        EXPECT_EQ(skipped, keeps ? 0 : 1);
    }
}

// The samples of a view resolve through a pass of their own that weighs them where the device reads them one by one, and through the end of the pass of the view elsewhere, which the log says once.
TEST(Renderer3DDeviceTest, WeighsTheSamplesOfViewsWhereTheDeviceReadsThem) {
    for (const bool reads : {true, false}) {
        // clang-format off
        const auto makeDevice = [reads] {
            gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
            capabilities.multisampledTextures = reads;
            return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
        };
        // clang-format on
        test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        ASSERT_TRUE(fixture.readShaders3D());
        std::vector<std::string> notes;
        // clang-format off
        test::LogListener listener([&notes](core::Log::Level, std::string_view line) {
            notes.emplace_back(line);
        });
        // clang-format on

        MeshData3D data;
        data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
        const Mesh3D mesh = Mesh3D::create(fixture.engine().getGraphics(), data);
        const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
        static_cast<void>(world->add({.mesh = mesh, .materials = {Material3D::create()}}));
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 10.0F};
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &camera](core::Engine& engine) {
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
        fixture.frames(3);
        listener.stop();

        const auto& device = dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
        const gpu::NullDevice::FrameRecord& frame = device.getLastFrame();
        ASSERT_EQ(frame.passes.size(), reads ? 3U : 2U);
        EXPECT_EQ(frame.passes[0].draws, 1);
        if (reads) {
            EXPECT_EQ(frame.passes[1].draws, 1);
            EXPECT_EQ(frame.passes[1].load, gpu::Device::Load::DontCare);
        }

        const auto averages = std::ranges::count_if(notes, [](const std::string& line) { return line.find("plain average") != std::string::npos; });
        EXPECT_EQ(averages, reads ? 0 : 1);

        camera.samples = 1;
        fixture.frames(1);
        EXPECT_EQ(device.getLastFrame().passes.size(), 2U);
    }
}

// Once its storage has grown, a frame that draws a lit world with shadows of every filter through two cameras, with more lights than a view takes and a caster that moves back and forth in every frame, so the tiles that see it draw in every frame while the others stay, allocates no more than an empty frame.
TEST_F(Renderer3DTest, DrawsAFrameThatRepeatsWithoutAllocating) {
    const Material3D opaque = Material3D::create();
    const Material3D blended = Material3D::create({.baseColor = {.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 0.5F}, .alphaMode = Material3D::AlphaMode::Blend, .doubleSided = true});
    const Material3D hashed = Material3D::create({.baseColor = {.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 0.5F}, .alphaMode = Material3D::AlphaMode::Hashed});
    const Material3D clipped = Material3D::create({.clipPlanes = {{.normal = {0.0F, 1.0F, 0.0F}}}, .clipShadows = true});
    std::vector<MeshInstance3D> instances;
    for (int index = 0; index < 50; ++index) {
        const Material3D& material = index % 7 == 0 ? clipped : (index % 3 == 0 ? blended : (index % 5 == 0 ? hashed : opaque));
        instances.push_back(addAt({static_cast<float>(index % 10) * 0.3F - 1.5F, static_cast<float>(index / 10) * 0.3F - 0.75F, 0.0F}, material));
    }

    world->joinClipGroup(instances.front(), world->addClipGroup({.planes = {{.normal = {0.0F, 0.0F, 1.0F}}}, .shadows = true}));
    static_cast<void>(world->addLight({.direction = {1.0F, -1.0F, -1.0F}, .castsShadows = true}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 2.0F, 2.0F}, .direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true, .lensFlare = true, .lightShafts = true}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {-1.0F, 2.0F, 2.0F}, .direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true, .shadowFilter = lighting3d::Light3D::ShadowFilter::Pcss}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {1.0F, 2.0F, 2.0F}, .direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true, .shadowFilter = lighting3d::Light3D::ShadowFilter::Vsm}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 1.0F, 1.0F}, .castsShadows = true, .shadowFilter = lighting3d::Light3D::ShadowFilter::Evsm}));
    std::vector<LightInstance3D> lights;
    for (int index = 0; index < 20; ++index) {
        lights.push_back(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {static_cast<float>(index % 5) - 2.0F, 1.0F, 0.0F}}));
    }

    static_cast<void>(addAt({0.0F, 1.0F, 0.0F}, Material3D::create({.overlay = true})));
    Camera3D side = camera;
    side.viewport = {0.75F, 0.0F, 0.25F, 0.25F};
    side.clear = Camera3D::Clear::Depth;
    side.antialiasing = "smaa";
    side.transparency = Camera3D::Transparency::Weighted;
    camera.antialiasing = "temporal";
    camera.post.effects = {{"bloom"}, {"lensFlares"}, {"lightShafts"}};
    camera.depthPrepass = true;
    camera.clipPlanes = {{.normal = {1.0F, 0.0F, 0.0F}}};
    camera.clear = Camera3D::Clear::Image;
    camera.background.image = fixture.engine().getGraphics().createTexture(4, 4, math::Color::white());
    std::size_t frame = 0;
    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) {
        world->setTransform(instances[0], placedAt({-1.5F, -0.75F, frame % 2 == 0 ? -1.0F : 0.0F}));
        lighting3d::Light3D light = world->getLight(lights[frame % lights.size()]);
        light.intensity += 1.0F;
        world->setLight(lights[frame++ % lights.size()], light);
        getRenderer().render(world, camera);
        getRenderer().render(world, side, {.order = 1});
    });
    // clang-format on
    EXPECT_EQ(drawn, empty);
}

// Once its storage has grown, a frame in which every instance and every copy of a batch moves, half of them in and out of the view, allocates no more than an empty frame.
TEST_F(Renderer3DTest, MovesEveryInstanceAndCopyWithoutAllocating) {
    constexpr std::size_t kCount = 600;
    const Material3D material = Material3D::create();
    std::vector<MeshInstance3D> instances;
    for (std::size_t index = 0; index < kCount; ++index) {
        instances.push_back(addAt({}, material));
    }

    const MeshInstance3D batched = addAt({}, material);
    static_cast<void>(world->addLight({.direction = {1.0F, -1.0F, -1.0F}, .castsShadows = true}));
    std::vector<float> copies(kCount * 16);
    std::size_t frame = 0;
    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) {
        const float side = ++frame % 2 == 0 ? 1.0F : 1000.0F;
        for (std::size_t index = 0; index < kCount; ++index) {
            const float shift = static_cast<float>(index) * 0.001F;
            const math::Mat4 placed = placedAt({index % 2 == 0 ? shift : shift * side, shift, -side * 0.01F});
            world->setTransform(instances[index], placed);
            std::ranges::copy(placed.values, copies.begin() + static_cast<std::ptrdiff_t>(index * 16));
        }

        world->setBatch(batched, std::span<const float>(copies));
        getRenderer().render(world, camera);
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_GT(getRenderer().getStats().uploadedBytes, 2 * kCount * sizeof(math::Mat4));
    EXPECT_EQ(drawn, empty);
}

// An outlined instance draws its mask after the G-buffer of its view, which it compares with, the search runs on the mask, and the edge draws over the image of the view on the screen, one draw for each outlined instance of a run. A view whose world has no outline pays nothing: no pass, no draw and no image of outlines.
TEST_F(Renderer3DTest, DrawsTheOutlinesOfInstancesOnlyWhileAnyHasOne) {
    const Material3D material = Material3D::create();
    const MeshInstance3D first = addAt({-1.0F, 0.0F, 0.0F}, material);
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, material));
    const MeshInstance3D third = addAt({1.0F, 0.0F, 0.0F}, material);
    renderWorldEachFrame();
    fixture.frames(2);
    const std::size_t bareImages = getGpu().getImageCount();
    ASSERT_EQ(getGpu().getLastFrame().passes.size(), 3U);
    const Renderer3D::Stats bare = getRenderer().getStats();

    world->setOutline(first, RenderWorld3D::Outline{});
    world->setOutline(third, RenderWorld3D::Outline{.color = math::Color::black()});
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr);

    // The G-buffer, the mask with a draw for each outlined instance, the search, the view and its resolve, and the screen with the image of the view and its edge.
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 6U);
    EXPECT_EQ(frame.passes[0].draws, 1);
    EXPECT_EQ(frame.passes[1].draws, 2);
    EXPECT_EQ(frame.passes[2].draws, 1);
    EXPECT_EQ(frame.passes[3].instances, 3);
    EXPECT_TRUE(frame.passes[5].swapchain);
    EXPECT_EQ(frame.passes[5].draws, 2);
    EXPECT_EQ(getRenderer().getStats().passes, bare.passes + 3U);
    EXPECT_EQ(getRenderer().getStats().drawCalls, bare.drawCalls + 5U);
    const std::size_t outlinedImages = getGpu().getImageCount();
    EXPECT_GT(outlinedImages, bareImages);

    // The mask, its samples, its depth and the image of the search leave with the last outline, while the G-buffer stays for the next one.
    world->setOutline(first, std::nullopt);
    world->setOutline(third, std::nullopt);
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 3U);
    EXPECT_EQ(getRenderer().getStats().passes, bare.passes);
    EXPECT_EQ(getRenderer().getStats().drawCalls, bare.drawCalls);
    EXPECT_EQ(getGpu().getImageCount(), outlinedImages - 4U);
}

// The outline of an instance that a probe sees stays out of the light that the probe captures, so no line of a selection shines in a reflection.
TEST_F(Renderer3DTest, KeepsTheOutlinesOutOfTheLightThatAProbeCaptures) {
    static_cast<void>(addAt({}, Material3D::create()));
    const MeshInstance3D marked = addAt({0.0F, 0.0F, -2.0F}, Material3D::create());
    world->setLayers(marked, 2U);
    camera.layers = 1U;
    const ReflectionProbeInstance3D probe = world->addReflectionProbe({.resolution = 16, .facesPerFrame = 6});
    renderWorldEachFrame();
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().reflectionProbes == 1 && !getRenderer().isAwaitingProbes(); }));

    // clang-format off
    const auto countCapture = [this, probe] {
        fixture.frames(4);
        world->refreshReflectionProbe(probe);
        EXPECT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().reflectionProbeFaces == 6U; }));
        return getGpu().getLastFrame().passes.size();
    };
    // clang-format on
    const std::size_t passes = countCapture();
    world->setOutline(marked, RenderWorld3D::Outline{});
    EXPECT_EQ(countCapture(), passes);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The mask of an outlined instance holds every shell of its coat, so the outline surrounds the strands of its fur and not its skin alone.
TEST_F(Renderer3DTest, OutlinesTheWholeCoatOfAnInstance) {
    const graphics3d::Shaders3D& shaders = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    const Material3D coat = Material3D::create({.alphaMode = Material3D::AlphaMode::Mask, .shells = 8, .shader = shaders.getSurface("fur")});
    const Mesh3D body = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    static_cast<void>(world->add({.mesh = body, .materials = {coat}, .transform = placedAt({-1.0F, 0.0F, 0.0F})}));
    static_cast<void>(world->add({.mesh = body, .materials = {coat}, .transform = placedAt({1.0F, 0.0F, 0.0F}), .outline = RenderWorld3D::Outline{}}));
    renderWorldEachFrame();
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr);

    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 6U);
    EXPECT_EQ(frame.passes[1].draws, 1);
    EXPECT_EQ(frame.passes[1].instances, 8);
}

// A view whose camera clears only its depth and draws blended surfaces draws them in a pass of their own after the others, which keeps the light that they add to what lies behind the view as a second color of its image, and one that runs an effect that adds light, such as bloom, clears an image of that light for the effect. A view that clears its color, or that clears only its depth and has neither, draws in the passes and images of a view without that light.
TEST_F(Renderer3DTest, KeepsTheAddedLightOnlyInAViewThatClearsItsDepthAndAddsLight) {
    struct Drawn {
        std::size_t passes = 0;
        std::size_t images = 0;
        std::ptrdiff_t addingPasses = 0;
    };

    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create()));
    renderWorldEachFrame();
    // clang-format off
    const auto draw = [this](Camera3D::Clear clear) {
        camera.clear = clear;
        fixture.frames(2);
        EXPECT_EQ(fixture.engine().getError(), nullptr);
        const std::vector<gpu::NullDevice::PassRecord>& passes = getGpu().getLastFrame().passes;
        const std::ptrdiff_t adding = std::ranges::count_if(passes, [](const gpu::NullDevice::PassRecord& pass) {
            return pass.colors == 2;
        });
        return Drawn{.passes = passes.size(), .images = getGpu().getImageCount(), .addingPasses = adding};
    };
    // clang-format on

    const Drawn opaqueColor = draw(Camera3D::Clear::Color);
    const Drawn opaqueDepth = draw(Camera3D::Clear::Depth);
    EXPECT_EQ(opaqueDepth.passes, opaqueColor.passes);
    EXPECT_EQ(opaqueDepth.images, opaqueColor.images);
    EXPECT_EQ(opaqueDepth.addingPasses, 0);

    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.baseColor = {.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 0.5F}, .alphaMode = Material3D::AlphaMode::Blend})));
    const Drawn blendedColor = draw(Camera3D::Clear::Color);
    EXPECT_EQ(blendedColor.passes, opaqueColor.passes);
    EXPECT_EQ(blendedColor.addingPasses, 0);
    // The view takes the pass of its blended surfaces and the pass that resolves the samples of the added light by their brightness, as the pass after the view does for its light.
    const Drawn blendedDepth = draw(Camera3D::Clear::Depth);
    EXPECT_EQ(blendedDepth.passes, opaqueColor.passes + 2U);
    EXPECT_EQ(blendedDepth.addingPasses, 1);
    EXPECT_GT(blendedDepth.images, blendedColor.images);

    // The bloom of the light alone takes one pass more where it adds its glow to the cleared image of the added light, which takes a pass of its own.
    world = std::make_shared<RenderWorld3D>();
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create()));
    camera.post.effects = {{"bloom"}};
    const Drawn glowingColor = draw(Camera3D::Clear::Color);
    const Drawn glowingDepth = draw(Camera3D::Clear::Depth);
    EXPECT_EQ(glowingDepth.passes, glowingColor.passes + 2U);
    EXPECT_EQ(glowingDepth.addingPasses, 0);
}

// The sprites, texts, lines and points of a view whose camera clears only its depth, such as the name over a tool that the person holds, draw in the pass of the blended surfaces, lit or not.
TEST_F(Renderer3DTest, DrawsSpritesTextsLinesAndPointsInAViewThatClearsOnlyItsDepth) {
    const Graphics3DPlugin& graphics = fixture.engine().getService<Graphics3DPlugin>();
    const graphics::Texture sheet = fixture.engine().getGraphics().createTexture(graphics::Image(8, 8));
    const std::vector<math::Vec3> places{{-0.5F, 0.0F, 0.0F}, {0.5F, 0.0F, 0.0F}};
    for (const bool lit : {false, true}) {
        world->addPart(graphics.createSprite({.texture = sheet, .billboard = {.lit = lit}}));
        world->addPart(graphics.createText({.text = "Lamp", .billboard = {.lit = lit}}));
        world->addPart(graphics.createLines({.data = std::make_shared<const LineData3D>(LineData3D{.points = places}), .draw = {.lit = lit}}));
        world->addPart(graphics.createPoints({.data = std::make_shared<const PointData3D>(PointData3D{.points = places}), .draw = {.lit = lit}}));
    }

    camera.clear = Camera3D::Clear::Depth;
    renderWorldEachFrame();
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();

    int blendedDraws = 0;
    for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
        if (pass.colors == 2) {
            blendedDraws += pass.draws;
        }
    }

    EXPECT_EQ(blendedDraws, 8);
}

// The mask tells the outlines of one view apart by the bits of one channel, so a frame whose instances ask for more different outlines than a view draws fails with the bound, while equal outlines share one.
TEST_F(Renderer3DTest, RefusesMoreDifferentOutlinesThanAViewDraws) {
    const Material3D material = Material3D::create();
    for (std::size_t index = 0; index <= 16; ++index) {
        const MeshInstance3D instance = addAt({static_cast<float>(index) * 0.1F - 0.8F, 0.0F, 0.0F}, material);
        world->setOutline(instance, RenderWorld3D::Outline{.width = 1.0F + static_cast<float>(index % 16)});
    }

    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    static_cast<void>(world->add({.mesh = mesh, .materials = {material}, .outline = RenderWorld3D::Outline{.width = 20.0F}}));
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_EQ(std::string(fixture.engine().getError()->what()), "A 3D view draws at most 16 different outlines in a frame, and its mesh instances ask for more. Give more of them the same outline, with the same colors, width, hidden opacity, glow and pulse.");
}

// A frame that draws the outlines of the frame before, while an outlined instance and a light change, allocates nothing more than an empty frame.
TEST_F(Renderer3DTest, DrawsTheOutlinesOfAFrameThatRepeatsWithoutAllocating) {
    const Material3D material = Material3D::create();
    std::vector<MeshInstance3D> instances;
    for (int index = 0; index < 12; ++index) {
        instances.push_back(addAt({static_cast<float>(index % 4) * 0.5F - 0.75F, static_cast<float>(index / 4) * 0.5F - 0.5F, 0.0F}, material));
        world->setOutline(instances.back(), RenderWorld3D::Outline{.width = index % 2 == 0 ? 2.0F : 4.0F, .hiddenOpacity = 0.0F});
    }

    camera.antialiasing = "temporal";
    std::size_t frame = 0;
    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) {
        world->setTransform(instances[frame++ % instances.size()], placedAt({0.0F, 0.0F, -1.0F}));
        getRenderer().render(world, camera);
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(drawn, empty);
}

// The numbers of logarithmic depth that a view hands its programs and effects let reversed depth, which `haylen_log_depth` of the shader library takes as the base 2 logarithm of the far distance over the distance times the second number, hold two surfaces ten centimeters apart fifty kilometers away more than 8 steps of a float apart, while the depth from the near plane onward, which reversed depth would subtract from 1, rounds them at most 3 steps apart, where the rounding of the logarithm of a GPU swaps them.
TEST_F(Renderer3DTest, GivesReversedLogarithmicDepthTheStepsOfFloatsNearTheFarPlane) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red});
    const core::Connection connection = getRenderer().addEffect("recorded", effect);
    static_cast<void>(addAt({0.0F, 0.0F, -1.0F}, Material3D::create()));
    camera.effects = {"recorded"};
    camera.nearPlane = 0.01F;
    camera.farPlane = 100000.0F;
    camera.logarithmicDepth = true;
    renderWorldEachFrame();
    fixture.frames(1);
    ASSERT_EQ(effect->runs, 1);

    const std::array<float, 4>& numbers = effect->reconstruction.depth;
    const auto reversed = [&](float distance) { return -std::log2(distance * numbers[3]) * numbers[1]; };
    const auto spread = [&](float distance) { return std::log2(distance * numbers[0]) * numbers[1]; };
    const auto steps = [](float larger, float smaller) { return std::bit_cast<std::int32_t>(larger) - std::bit_cast<std::int32_t>(smaller); };
    EXPECT_GT(steps(reversed(49999.9F), reversed(50000.0F)), 8);
    EXPECT_LE(steps(spread(50000.0F), spread(49999.9F)), 3);
}

// A camera that names effects draws its opaque and masked surfaces into a G-buffer of one sample before its view, without the blended ones, the effects run in the order it names them with the images and the numbers of the view, and the lit surfaces read the occlusion image only once an effect wrote it.
TEST_F(Renderer3DTest, RunsTheEffectsOfACameraOnTheSurfacesOfItsGBuffer) {
    const auto first = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{});
    const auto second = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red});
    const core::Connection firstConnection = getRenderer().addEffect("first", first);
    const core::Connection secondConnection = getRenderer().addEffect("second", second);
    static_cast<void>(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Mask})));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.baseColor = {.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 0.5F}, .alphaMode = Material3D::AlphaMode::Blend})));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient}));
    camera.effects = {"first", "second"};
    renderWorldEachFrame();
    fixture.frames(1);

    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 4U);
    EXPECT_EQ(frame.passes[0].draws, 2);
    EXPECT_EQ(frame.passes[1].draws, 3);
    EXPECT_EQ(first->runs, 1);
    EXPECT_EQ(second->runs, 1);
    EXPECT_TRUE(second->images);
    EXPECT_EQ(second->view, 0U);
    EXPECT_EQ(second->width, first->width);
    EXPECT_GT(second->width, 0);
    EXPECT_FLOAT_EQ(second->reconstruction.size[0], static_cast<float>(second->width));
    EXPECT_FLOAT_EQ(second->reconstruction.size[1], static_cast<float>(second->height));
    EXPECT_EQ(getRenderer().getStats().effects, 2U);

    // A camera without effects draws no G-buffer.
    camera.effects.clear();
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 3U);
    EXPECT_EQ(second->runs, 1);
}

// The sky of an atmosphere follows the light of its sun. A sun that moves bakes the sky again behind frames that stay complete, since the light of the sky before it goes on until the new one is read, and a sun under the horizon neither lights nor casts shadows, while the light that the app set stays as it is.
TEST_F(Renderer3DTest, FollowsTheSunOfAnAtmosphereWithoutHoldingItsFramesBack) {
    static_cast<void>(addAt({}, Material3D::create()));
    lighting3d::Light3D sun{.intensity = 3.0F, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true};
    const LightInstance3D light = world->addLight(sun);
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16}));
    camera.clear = Camera3D::Clear::Environment;
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_FALSE(fixture.engine().isFrameComplete());
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isBakingEnvironments(); }));
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().lights, 1U);
    EXPECT_EQ(countEnvironmentPasses(), 0);
    EXPECT_FALSE(getRenderer().isSettling());

    // The sea stays where it was as the origin of the world moves with the eye, so the sky stays as it is.
    world->setOrigin({0.0, 5000.0, 0.0});
    camera.shiftOrigin({0.0, 5000.0, 0.0});
    fixture.frames(1);
    EXPECT_FALSE(getRenderer().isSettling());

    // A sun that jumps bakes the whole sky in that frame: its table, its six faces, the twelve of the reflection and its harmonics.
    sun.direction = math::Vec3{1.0F, -1.0F, 0.0F}.getNormalized();
    world->setLight(light, sun);
    fixture.frames(1);
    EXPECT_TRUE(fixture.engine().isFrameComplete());
    EXPECT_EQ(countEnvironmentPasses(), 20);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isSettling(); }));

    // A sun that moves on bakes over frames: the first one draws the sky with its table and its harmonics, and each of the others one face of the two levels of the reflection.
    sun.direction = math::Vec3{1.0F, -1.02F, 0.0F}.getNormalized();
    world->setLight(light, sun);
    for (int frame = 0; frame < EnvironmentBaker3D::kFollowSteps; ++frame) {
        fixture.frames(1);
        EXPECT_TRUE(fixture.engine().isFrameComplete());
        EXPECT_TRUE(getRenderer().isSettling()) << frame;
        EXPECT_EQ(countEnvironmentPasses(), frame == 0 ? 8 : 2) << frame;
    }
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isSettling(); }));
    EXPECT_EQ(countEnvironmentPasses(), 0);

    // A sun that moves in every frame lets each bake come to its end, so the light of its sky moves on too.
    int bakingFrames = 0;
    for (int frame = 0; frame < 3 * EnvironmentBaker3D::kFollowSteps; ++frame) {
        sun.direction = math::Vec3{1.0F, -1.02F - 0.01F * static_cast<float>(frame + 1), 0.0F}.getNormalized();
        world->setLight(light, sun);
        fixture.frames(1);
        bakingFrames += countEnvironmentPasses() > 1 ? 1 : 0;
    }
    EXPECT_GE(bakingFrames, 2 * EnvironmentBaker3D::kFollowSteps);

    sun.direction = math::Vec3{1.0F, 0.2F, 0.0F}.getNormalized();
    world->setLight(light, sun);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().lights, 0U);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);
    EXPECT_EQ(world->getLight(light).intensity, 3.0F);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A gradient whose colors move on by the steps of a day bakes over frames like the sky of an atmosphere, while an ambient light of its own colors follows at once and needs no bake.
TEST_F(Renderer3DTest, FollowsTheColorsOfAGradientOverFrames) {
    using Environment = lighting3d::Environment3D;
    static_cast<void>(addAt({}, Material3D::create()));
    Environment environment = Environment::create({.sky = Environment::Sky::Gradient, .gradient = {.zenithColor = math::Color::fromHex(0xFF3A6FB4)}, .ambient = Environment::Ambient::Hemisphere, .resolution = 16});
    world->setEnvironment(environment);
    camera.clear = Camera3D::Clear::Environment;
    renderWorldEachFrame();
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isBakingEnvironments(); }));
    fixture.frames(1);
    EXPECT_EQ(countEnvironmentPasses(), 0);

    // The first frame draws the six faces of the sky and each of the others one face of the two levels of the reflection.
    Environment::Options options = environment.getOptions();
    options.gradient.zenithColor = math::Color::fromHex(0xFF305C98);
    options.ambientColor = math::Color::fromHex(0xFFC0C0C0);
    environment.setOptions(options);
    for (int frame = 0; frame < EnvironmentBaker3D::kFollowSteps; ++frame) {
        fixture.frames(1);
        EXPECT_TRUE(getRenderer().isSettling()) << frame;
        EXPECT_EQ(countEnvironmentPasses(), frame == 0 ? 6 : 2) << frame;
    }
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isSettling(); }));

    // The ambient light alone bakes nothing.
    options.ambientColor = math::Color::fromHex(0xFFA0A0A0);
    environment.setOptions(options);
    fixture.frames(1);
    EXPECT_EQ(countEnvironmentPasses(), 0);

    // A sky that jumps, such as from a day to a night, bakes whole in its frame.
    options.gradient = {.zenithColor = math::Color::fromHex(0xFF101830), .horizonColor = math::Color::fromHex(0xFF182038), .groundColor = math::Color::fromHex(0xFF0C0C10)};
    environment.setOptions(options);
    fixture.frames(1);
    EXPECT_EQ(countEnvironmentPasses(), 18);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A sky shader that takes the place of a sky holds no frame back while its program compiles and its light bakes. The rotation of the world turns it without another bake, since no sun shines on it, and a camera with the same sky of its own, which the world never turns, keeps one bake apart.
TEST_F(Renderer3DTest, TurnsTheSkyOfAShaderWithoutAnotherBake) {
    static_cast<void>(addAt({}, Material3D::create()));
    world->setTimeScale(0.0F);
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Gradient, .resolution = 16}));
    camera.clear = Camera3D::Clear::Environment;
    std::optional<Camera3D> second;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        getRenderer().render(world, camera);
        if (second) {
            getRenderer().render(world, *second);
        }
    });
    // clang-format on
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isSettling() && !getRenderer().isBakingEnvironments(); }));

    const lighting3d::Environment3D sky = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Shader, .shader = graphics::Shader::parse(test::MaterialShaders::read("sky-faces")), .resolution = 16});
    world->setEnvironment(sky);
    bool complete = true;
    // clang-format off
    const auto settles = [&] {
        complete = complete && fixture.engine().isFrameComplete();
        return !getRenderer().isSettling();
    };
    // clang-format on
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil(settles));
    EXPECT_TRUE(complete);

    float angle = 0.0F;
    // clang-format off
    const auto countTurnedPasses = [&] {
        angle += 0.1F;
        world->setEnvironmentRotation(math::Quat::fromAxisAngle(math::Vec3::up(), angle));
        fixture.frames(1);
        return countEnvironmentPasses();
    };
    // clang-format on
    for (int frame = 0; frame < 4; ++frame) {
        EXPECT_EQ(countTurnedPasses(), 0) << frame;
    }

    // The bake of the camera draws its six faces, the twelve of the reflection and its harmonics.
    second = camera;
    second->environment = sky;
    EXPECT_EQ(countTurnedPasses(), 19);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isSettling(); }));
    for (int frame = 0; frame < 4; ++frame) {
        EXPECT_EQ(countTurnedPasses(), 0) << frame;
    }
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A sky shader that says how its sky moves compiles that program before the view first shows the sky, even while the sky stands still, so a sky that starts to move never smears for the frames that a compilation takes.
TEST_F(Renderer3DTest, CompilesTheMotionOfASkyShaderBeforeTheSkyMoves) {
    lighting3d::Environment3D sky = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Shader, .shader = graphics::Shader::parse(test::MaterialShaders::read("sky-faces")), .resolution = 16});
    sky.set("spin", std::array<float, 1>{1.5F});
    world->setTimeScale(0.0F);
    world->setEnvironment(sky);
    camera.clear = Camera3D::Clear::Environment;
    camera.antialiasing = "temporal";
    renderWorldEachFrame();
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && !getRenderer().isBakingEnvironments(); }));

    const std::uint64_t compiled = getGpu().getPipelineCounts().compiled;
    world->setTimeScale(1.0F);
    fixture.frames(2);
    EXPECT_EQ(getGpu().getPipelineCounts().compiled, compiled);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Clouds in the wind bake the light of their sky again only now and then, and those of a paused world never do.
TEST_F(Renderer3DTest, BakesTheSkyOfCloudsInTheWindNowAndThen) {
    static_cast<void>(addAt({}, Material3D::create()));
    static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {0.0F, -1.0F, 0.0F}}));
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .clouds = {lighting3d::Environment3D::CloudLayer{.wind = {200.0F, 0.0F}}}, .resolution = 16}));
    camera.clear = Camera3D::Clear::Environment;
    renderWorldEachFrame();
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isBakingEnvironments(); }));

    constexpr int kFrames = 600;
    int bakingFrames = 0;
    for (int frame = 0; frame < kFrames; ++frame) {
        fixture.frames(1);
        bakingFrames += countEnvironmentPasses() > 0 ? 1 : 0;
    }
    EXPECT_GT(bakingFrames, 0);
    EXPECT_LT(bakingFrames, kFrames / 2);

    world->setTimeScale(0.0F);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isSettling(); }));
    for (int frame = 0; frame < kFrames; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(countEnvironmentPasses(), 0) << frame;
    }
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A still view keeps its shadows and its sky on the GPU, so the first frame on the device that replaces a lost one draws both again, and a capture whose frame the lost device committed last goes on to its end, next to what the app made before the next frame.
TEST_F(Renderer3DTest, DrawsTheShadowsTheSkyAndTheCaptureAgainAfterTheGpuIsLost) {
    static_cast<void>(addAt({}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 30.0F, .position = {0.0F, 2.0F, 0.0F}, .castsShadows = true}));
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Gradient, .resolution = 16}));
    renderWorldEachFrame();
    fixture.frames(1);
    const std::size_t firstPasses = getGpu().getLastFrame().passes.size();
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isBakingEnvironments(); }));
    fixture.frames(1);
    ASSERT_EQ(getRenderer().getStats().shadowTiles, 0U);
    ASSERT_LT(getGpu().getLastFrame().passes.size(), firstPasses);

    std::optional<Renderer3D::Capture> captured;
    std::string failure;
    const core::LifetimeSource owner;
    Camera3D measured = camera;
    measured.autoExposure = Camera3D::AutoExposure{};
    // clang-format off
    getRenderer().capture(world, measured, {.width = 64, .height = 64}, [&captured, &failure](core::Result<Renderer3D::Capture> capture) {
        if (capture.isOk()) {
            captured = std::move(capture).getValue();
        } else {
            failure = capture.getFailure().message;
        }
    }, owner.getLifetime());
    // clang-format on
    getGpu().loseAtCommit();
    fixture.frames(1);
    ASSERT_TRUE(getGpu().isLost());
    EXPECT_EQ(failure, "");
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2};
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data), .materials = {Material3D::create()}, .transform = placedAt({1.0F, 0.0F, 0.0F})}));
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().shadowTiles > 0; }));
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 6U);
    EXPECT_GE(getGpu().getLastFrame().passes.size(), firstPasses);
    ASSERT_TRUE(fixture.frameUntil([&captured, &failure] { return captured.has_value() || !failure.empty(); }));
    EXPECT_TRUE(captured.has_value()) << failure;
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The image of a path traced view gathers its samples over the frames, stays as it is once it has them all, and starts over when the camera or the world moves.
TEST_F(Renderer3DTest, GathersThePathsOfAViewUntilItsImageIsDone) {
    MeshData3D data;
    data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    data.normals.assign(3, {0.0F, 0.0F, 1.0F});
    data.indices = {0, 1, 2};
    const MeshInstance3D instance = world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data, {.dynamic = true}), .materials = {Material3D::create()}});
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_FALSE(getRenderer().findPathTracing(world, camera).has_value());

    // clang-format off
    const auto isDone = [this] {
        return getRenderer().findPathTracing(world, camera)->state == PathTracing3D::State::Done;
    };
    // clang-format on
    camera.pathTracing = PathTracing3D{.samples = 2};
    ASSERT_TRUE(fixture.frameUntil(isDone));
    EXPECT_EQ(getRenderer().findPathTracing(world, camera)->samples, 2);
    EXPECT_EQ(getRenderer().findPathTracing(world, camera)->total, 2);
    fixture.frames(1);
    EXPECT_TRUE(isDone());
    const int still = getGpu().getLastFrame().dispatches;

    camera.position.x += 0.5F;
    fixture.frames(1);
    EXPECT_EQ(getRenderer().findPathTracing(world, camera)->state, PathTracing3D::State::Tracing);
    EXPECT_LT(getRenderer().findPathTracing(world, camera)->samples, 2);
    EXPECT_GT(getGpu().getLastFrame().dispatches, still);
    ASSERT_TRUE(fixture.frameUntil(isDone));

    world->setTransform(instance, placedAt({0.0F, 0.5F, 0.0F}));
    fixture.frames(1);
    EXPECT_FALSE(isDone());
    ASSERT_TRUE(fixture.frameUntil(isDone));

    // The answer holds for the world and the camera as they are now, before a frame draws them.
    EXPECT_EQ(getRenderer().findPathTracing(std::make_shared<RenderWorld3D>(), camera)->state, PathTracing3D::State::Preparing);
    Camera3D aside = camera;
    aside.position.x += 1.0F;
    EXPECT_EQ(getRenderer().findPathTracing(world, aside)->samples, 0);

    // An instance that shows otherwise without a move starts the image over too, as do the lights and the sky of the world and a material that takes other options.
    Material3D painted = Material3D::create();
    // clang-format off
    const std::vector<std::pair<std::string_view, std::function<void()>>> changes{
        {"materials", [this, instance] { world->setMaterials(instance, {Material3D::create({.baseColor = math::Color::black()})}); }},
        {"layers", [this, instance] { world->setLayers(instance, 1); }},
        {"casts shadows", [this, instance] { world->setCastsShadows(instance, false); }},
        {"receives shadows", [this, instance] { world->setReceivesShadows(instance, false); }},
        {"shadow only", [this, instance] { world->setShadowOnly(instance, true); }},
        {"shows again", [this, instance] { world->setShadowOnly(instance, false); }},
        {"draw distance", [this, instance] { world->setDrawDistance(instance, 0.0F, 50.0F); }},
        {"hidden", [this, instance] { world->setVisible(instance, false); }},
        {"visible", [this, instance] { world->setVisible(instance, true); }},
        {"light", [this] { static_cast<void>(world->addLight({.intensity = 2.0F})); }},
        {"environment", [this] { world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .resolution = 16})); }},
        {"painted", [this, instance, &painted] { world->setMaterials(instance, {painted}); }},
        {"options of a material", [&painted] { painted.setOptions({.baseColor = math::Color::black()}); }},
    };
    // clang-format on
    for (const auto& [name, change] : changes) {
        change();
        EXPECT_EQ(getRenderer().findPathTracing(world, camera)->state, PathTracing3D::State::Preparing) << name;
        EXPECT_EQ(getRenderer().findPathTracing(world, camera)->samples, 0) << name;
        fixture.frames(1);
        EXPECT_FALSE(isDone()) << name;
        ASSERT_TRUE(fixture.frameUntil(isDone)) << name;
    }

    // A render target on a material starts the image over in the frames that draw into it alone.
    const graphics::RenderTarget screen = fixture.engine().getGraphics().createRenderTarget(4, 4);
    bool drawsScreen = true;
    drawWithTarget(screen, drawsScreen);
    world->setMaterials(instance, {Material3D::create({.baseColorTexture = screen.getTexture()})});
    fixture.frames(2);
    drawsScreen = false;
    ASSERT_TRUE(fixture.frameUntil(isDone));
    drawsScreen = true;
    ASSERT_TRUE(fixture.frameUntil([&isDone] { return !isDone(); }));
    drawsScreen = false;
    ASSERT_TRUE(fixture.frameUntil(isDone));

    // A camera whose near plane leans cannot trace, and says why.
    camera.obliquePlane = math::Plane3D{.normal = {0.0F, 0.0F, -1.0F}, .distance = 2.0F};
    fixture.frames(1);
    EXPECT_EQ(getRenderer().findPathTracing(world, camera)->state, PathTracing3D::State::Unsupported);
    EXPECT_FALSE(getRenderer().findPathTracing(world, camera)->reason.empty());

    // Clip planes cut no path, so a camera that holds them draws its surfaces, which its planes cut.
    camera.obliquePlane.reset();
    camera.clipPlanes = {math::Plane3D{.normal = {1.0F, 0.0F, 0.0F}, .distance = 0.0F}};
    fixture.frames(1);
    EXPECT_EQ(getRenderer().findPathTracing(world, camera)->state, PathTracing3D::State::Unsupported);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The air dims the light of the sun by the height of each eye, so a view that climbs changes its own light alone, and the image of a view of the same world that holds still gets done.
TEST_F(Renderer3DTest, FinishesTheImageOfAViewWhileAnotherClimbsThroughTheAir) {
    MeshData3D data;
    data.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    data.normals.assign(3, {0.0F, 0.0F, 1.0F});
    data.indices = {0, 1, 2};
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data, {.dynamic = true}), .materials = {Material3D::create()}}));
    static_cast<void>(world->addLight({.intensity = 3.0F, .direction = math::Vec3{1.0F, -1.0F, 0.0F}.getNormalized()}));
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16}));
    camera.pathTracing = PathTracing3D{.samples = 2};
    Camera3D climbing = camera;
    // clang-format off
    drawEachFrame([this, &climbing](core::Engine&) {
        climbing.position.y += 10.0F;
        getRenderer().render(world, climbing);
        getRenderer().render(world, camera);
    });
    // clang-format on
    EXPECT_TRUE(fixture.frameUntil([this] { return getRenderer().findPathTracing(world, camera)->state == PathTracing3D::State::Done; }));
    EXPECT_EQ(getRenderer().findPathTracing(world, climbing)->state, PathTracing3D::State::Tracing);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The first step of a capture measures the automatic exposure that every tile keeps, so it waits for the ambient light of a new sky, without which the image would come out too bright.
TEST_F(Renderer3DTest, MeasuresTheExposureOfACaptureOnceTheLightOfItsSkyArrived) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red});
    const core::Connection connection = getRenderer().addEffect("recorded", effect);
    static_cast<void>(addAt({}, Material3D::create()));
    camera.effects = {"recorded"};
    camera.autoExposure = Camera3D::AutoExposure{};
    camera.environment = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Studio, .resolution = 16});
    const core::LifetimeSource owner;
    getRenderer().capture(world, camera, {.width = 64, .height = 64}, [](const core::Result<Renderer3D::Capture>&) {}, owner.getLifetime());

    // The step draws in every frame until the light arrived, so the last frame that drew it is the one whose measure holds.
    int seen = 0;
    bool measured = false;
    bool lit = false;
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([this, &effect, &seen, &measured, &lit] {
        const bool drew = std::exchange(seen, effect->runs) != effect->runs;
        if (drew && effect->tile.capture != 0 && effect->tile.reach == 0) {
            measured = true;
            lit = !getRenderer().isBakingEnvironments();
        }

        return !effect->tiles.empty();
    }, std::chrono::seconds(60)));
    // clang-format on
    EXPECT_TRUE(measured);
    EXPECT_TRUE(lit) << "The exposure was measured before the light of the sky arrived.";
}

// A capture larger than its tiles draws its image over the next frames, next to the view of the screen: the whole view measures the automatic exposure first, then each tile draws its part with the guard band that lies within the image, whose place, reach and capture its effects read, and the image comes back with the count of the tiles and the sentences of what the capture changed.
TEST_F(Renderer3DTest, DrawsACaptureInTilesWithAGuardBandAndTellsWhatItChanged) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red});
    const core::Connection connection = getRenderer().addEffect("recorded", effect);
    static_cast<void>(addAt({}, Material3D::create()));
    camera.effects = {"recorded"};
    camera.autoExposure = Camera3D::AutoExposure{};
    renderWorldEachFrame();
    // The first view of the renderer reads its shaders, which takes seconds under the sanitizers, so a view draws before the capture and the wait for the capture covers its own frames.
    fixture.frames(1);

    std::optional<Renderer3D::Capture> captured;
    std::string failure;
    const core::LifetimeSource owner;
    // clang-format off
    getRenderer().capture(world, camera, {.width = 900, .height = 500, .tileSize = 512}, [&captured, &failure](core::Result<Renderer3D::Capture> capture) {
        if (capture.isOk()) {
            captured = std::move(capture).getValue();
        } else {
            failure = capture.getFailure().message;
        }
    }, owner.getLifetime());
    // clang-format on
    EXPECT_TRUE(getRenderer().isCapturing());
    ASSERT_TRUE(fixture.frameUntil([&captured, &failure] { return captured.has_value() || !failure.empty(); }));
    ASSERT_TRUE(captured.has_value()) << failure;
    EXPECT_FALSE(getRenderer().isCapturing());
    EXPECT_EQ(captured->tiles, 2);
    EXPECT_EQ(captured->image.getWidth(), 900);
    EXPECT_EQ(captured->image.getHeight(), 500);
    EXPECT_EQ(captured->changes, (std::vector<std::string>{"The automatic exposure measures the whole view once and holds in every tile.", "The recording effect reads 384 pixels around each pixel."}));

    // The first tile spans its 512 pixels and the band to its right, and the second starts the band before its core at 512.
    ASSERT_EQ(effect->tiles.size(), 2U);
    EXPECT_EQ(effect->tiles[0].x, 0);
    EXPECT_EQ(effect->tiles[0].width, 512 + Renderer3D::kGuardBand);
    EXPECT_EQ(effect->tiles[1].x, 512 - Renderer3D::kGuardBand);
    EXPECT_EQ(effect->tiles[1].width, 900 - 512 + Renderer3D::kGuardBand);
    EXPECT_EQ(effect->tiles[1].height, 500);
    EXPECT_EQ(effect->tiles[1].reach, Renderer3D::kGuardBand);
    EXPECT_NE(effect->tiles[0].capture, 0U);
    EXPECT_EQ(effect->tiles[1].capture, effect->tiles[0].capture);
}

// Each tile of a capture draws the level of detail of the whole image, though the instance fills more of the tile.
TEST_F(Renderer3DTest, DrawsTheLevelsOfTheWholeImageInTheTilesOfACapture) {
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2};
    data.lods = {{.screenSize = 0.5F, .submeshes = {{.firstIndex = 0, .indexCount = 3}}}};
    const Mesh3D detailed = Mesh3D::create(fixture.engine().getGraphics(), data);
    const MeshInstance3D instance = world->add({.mesh = detailed, .materials = {Material3D::create()}});
    const float share = detailed.getSphere().radius * camera.getProjectionMatrix({1.0F, 1.0F}, math::Mat4::DepthRange::ZeroToOne, false).get(1, 1) / 10.0F;
    world->setLodBias(instance, 0.4F / share);

    std::optional<Renderer3D::Capture> captured;
    const core::LifetimeSource owner;
    // clang-format off
    getRenderer().capture(world, camera, {.width = 1024, .height = 1024, .tileSize = 256}, [&captured](core::Result<Renderer3D::Capture> capture) {
        ASSERT_TRUE(capture.isOk()) << capture.getFailure().message;
        captured = std::move(capture).getValue();
    }, owner.getLifetime());
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); }));
    ASSERT_TRUE(captured.has_value());
    EXPECT_EQ(world->getLodLevel(instance), 1U);
}

// A capture from a place that no view showed yet waits until the parts of its world brought the detail that it asked for, and ends without a part that never does.
TEST_F(Renderer3DTest, WaitsInACaptureForThePartsThatStillLoad) {
    static_cast<void>(addAt({}, Material3D::create()));
    for (const int frames : {20, 1000}) {
        const auto part = std::make_shared<LoadingPart>(frames);
        world->addPart(part);
        std::optional<Renderer3D::Capture> captured;
        const core::LifetimeSource owner;
        // clang-format off
        getRenderer().capture(world, camera, {.width = 64, .height = 64}, [&captured](core::Result<Renderer3D::Capture> capture) {
            ASSERT_TRUE(capture.isOk()) << capture.getFailure().message;
            captured = std::move(capture).getValue();
        }, owner.getLifetime());
        // clang-format on
        ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); }));
        ASSERT_TRUE(captured.has_value());
        EXPECT_GE(part->prepared, std::min(frames, Renderer3D::kMaxTileFrames));
        EXPECT_LT(part->prepared, 200);
        world->removePart(*part);
    }
}

// The tiles of a capture whose camera shows lens flares read what the view of its whole image measured of each light, while the app draws the same world with flares on the screen in every frame of the capture.
TEST_F(Renderer3DTest, DrawsTheFlaresOfACaptureWhileTheScreenDrawsFlaresOfItsOwn) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.0F, -2.0F}, .lensFlare = true}));
    camera.post.effects = {{"lensFlares"}};
    renderWorldEachFrame();
    fixture.frames(1);

    std::optional<Renderer3D::Capture> captured;
    std::string failure;
    const core::LifetimeSource owner;
    // clang-format off
    getRenderer().capture(world, camera, {.width = 900, .height = 500, .tileSize = 512}, [&captured, &failure](core::Result<Renderer3D::Capture> capture) {
        if (capture.isOk()) {
            captured = std::move(capture).getValue();
        } else {
            failure = capture.getFailure().message;
        }
    }, owner.getLifetime());
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this, &captured, &failure] { return captured.has_value() || !failure.empty() || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    ASSERT_TRUE(captured.has_value()) << failure;
    EXPECT_EQ(captured->tiles, 2);
}

// The world lives on while a capture draws its tiles, so a light that begins to flare after the view of the whole image, and a preparation of the same view, leave the capture to go on to its end.
TEST_F(Renderer3DTest, EndsACaptureWhoseWorldGainsAFlareBetweenItsTiles) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.0F, -2.0F}, .lensFlare = true}));
    camera.post.effects = {{"lensFlares"}};
    std::optional<Renderer3D::Capture> captured;
    std::string failure;
    const core::LifetimeSource owner;
    // clang-format off
    getRenderer().capture(world, camera, {.width = 900, .height = 500, .tileSize = 512}, [&captured, &failure](core::Result<Renderer3D::Capture> capture) {
        if (capture.isOk()) {
            captured = std::move(capture).getValue();
        } else {
            failure = capture.getFailure().message;
        }
    }, owner.getLifetime());
    // clang-format on
    fixture.frames(1);
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 1.0F, -2.0F}, .lensFlare = true}));
    getRenderer().prepareWorld(world, camera, [](const core::Result<void>&) {}, owner.getLifetime());
    ASSERT_TRUE(fixture.frameUntil([this, &captured, &failure] { return captured.has_value() || !failure.empty() || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_TRUE(captured.has_value()) << failure;
}

// A capture refuses what it cannot draw, and a capture whose owner ended draws no more and never answers.
TEST_F(Renderer3DTest, RefusesCapturesItCannotDrawAndDropsThoseWhoseOwnerEnded) {
    const auto ignore = [](core::Result<Renderer3D::Capture>) {};
    // clang-format off
    const auto refusal = [this, &ignore](const std::shared_ptr<RenderWorld3D>& drawn, const Camera3D& seen, Renderer3D::CaptureOptions options) {
        try {
            getRenderer().capture(drawn, seen, options, ignore);
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(refusal(nullptr, camera, {.width = 64, .height = 64}), "A capture of a 3D view needs a render world to draw.");
    EXPECT_EQ(refusal(world, camera, {.width = 0, .height = 64}), "A capture of a 3D view must be from 1 to 16384 pixels on a side.");
    EXPECT_EQ(refusal(world, camera, {.width = 64, .height = 64, .tileSize = 100}), "The tile size of a capture must be a multiple of 64 from 64 to 15616, the largest tile that this device draws with its guard band at the resolution scale 1.");
    Camera3D eyes = camera;
    eyes.stereo = Camera3D::Stereo{};
    EXPECT_EQ(refusal(world, eyes, {.width = 64, .height = 64}), "A capture draws one view, so it takes a camera without stereo.");
    EXPECT_FALSE(getRenderer().isCapturing());

    core::LifetimeSource owner;
    // clang-format off
    getRenderer().capture(world, camera, {.width = 64, .height = 64}, [](core::Result<Renderer3D::Capture>) {
        FAIL() << "A capture answered an owner that ended.";
    }, owner.getLifetime());
    // clang-format on
    owner.end();
    fixture.frames(3);
    EXPECT_FALSE(getRenderer().isCapturing());
}

// A view whose effects stop reading the motion after an odd count of frames draws its G-buffer into its one depth image again, and lets go of the light of the frame before that no effect reads.
TEST_F(Renderer3DTest, DrawsItsGBufferIntoItsOneDepthImageOnceItsEffectsStopReadingTheMotion) {
    const auto moving = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red}, ViewEffect3D::Needs{.motion = true, .previousLight = true});
    const auto still = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red});
    const core::Connection movingConnection = getRenderer().addEffect("moving", moving);
    const core::Connection stillConnection = getRenderer().addEffect("still", still);
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    std::vector<std::string> errors;
    // clang-format off
    test::LogListener listener([&errors](core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Error) {
            errors.emplace_back(line);
        }
    });
    // clang-format on
    camera.effects = {"moving"};
    renderWorldEachFrame();
    fixture.frames(3);
    EXPECT_TRUE(moving->motion);
    EXPECT_TRUE(moving->previousLight);

    camera.effects = {"still"};
    fixture.frames(2);
    EXPECT_EQ(still->runs, 2);
    EXPECT_TRUE(still->images);
    EXPECT_FALSE(still->motion);
    EXPECT_FALSE(still->previousLight);
    EXPECT_TRUE(errors.empty()) << errors.front();
}

// A view whose last effect of the screen left draws as a view that never had one, without the copy of its light that the effect read in the next frame.
TEST_F(Renderer3DTest, DrawsNoPassForTheEffectsThatItsCameraNamesNoMore) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    renderWorldEachFrame();
    fixture.frames(3);
    const std::size_t plain = getGpu().getLastFrame().passes.size();

    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red}, ViewEffect3D::Needs{.motion = true, .previousLight = true});
    const core::Connection connection = getRenderer().addEffect("recorded", effect);
    camera.effects = {"recorded"};
    fixture.frames(3);
    EXPECT_GT(getGpu().getLastFrame().passes.size(), plain);

    camera.effects.clear();
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), plain);
}

// A camera that names an effect nobody added cannot draw, an effect whose owner ended leaves its name to the next one, and a blocked effect stays out of the views while its connection lasts.
TEST_F(Renderer3DTest, RunsOnlyTheConnectedEffectsThatItsCameraNames) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = gpu::Device::ColorMask::Red});
    camera.effects = {"missing"};
    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(refusal, "No effect of 3D views has the name \"missing\". Add the effect with \"addEffect\" before a camera names it.");

    std::optional<core::LifetimeSource> owner{std::in_place};
    getRenderer().addEffect("missing", effect, owner->getLifetime());
    EXPECT_THROW(static_cast<void>(getRenderer().addEffect("missing", effect)), std::invalid_argument);
    refusal.clear();
    fixture.frames(1);
    EXPECT_TRUE(refusal.empty());
    EXPECT_EQ(effect->runs, 1);

    owner.reset();
    fixture.frames(1);
    EXPECT_FALSE(refusal.empty());

    core::Connection connection = getRenderer().addEffect("missing", effect);
    connection.setBlocked(true);
    refusal.clear();
    fixture.frames(1);
    EXPECT_TRUE(refusal.empty());
    EXPECT_EQ(effect->runs, 1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 3U);
    EXPECT_THROW(static_cast<void>(getRenderer().addEffect("", effect)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getRenderer().addEffect("empty", nullptr)), std::invalid_argument);
}

// An effect that reads the motion and the light of the frame before gets a G-buffer that draws the motion into a second image, the depth image of the frame before and the light of the view without exposure, which the view keeps after it draws, and the history of a slot holds from the second frame on. The frames in a row that draw the same camera, instances and lights count up and start over when the camera or an instance moves.
TEST_F(Renderer3DTest, GivesItsEffectsTheMotionAndTheLightOfTheFrameBefore) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true, .previousLight = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    const MeshInstance3D instance = addAt({0.0F, 0.0F, 0.0F}, Material3D::create());
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient}));
    camera.effects = {"recording"};
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_TRUE(effect->motion);
    EXPECT_TRUE(effect->previousLight);
    EXPECT_FALSE(effect->history);
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_FALSE(frame.passes.empty());
    EXPECT_EQ(frame.passes[0].colors, 2U);

    fixture.frames(1);
    EXPECT_TRUE(effect->history);
    fixture.frames(2);
    EXPECT_EQ(effect->stillFrames, 3U);

    camera.position = {0.0F, 0.0F, 9.0F};
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 1U);

    world->setTransform(instance, placedAt({0.0F, 0.5F, 0.0F}));
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
}

// A move of the origin of the world together with its camera is no motion: the view keeps its history, the camera of the frame before stands where the one of this frame does and an instance that stands still keeps its own matrix as that of the frame before.
TEST_F(Renderer3DTest, SeesNoMotionAsTheOriginOfTheWorldMoves) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    static_cast<void>(addAt({100.0F, 0.0F, 0.0F}, Material3D::create()));
    camera.position = {100.0F, 0.0F, 6.0F};
    camera.effects = {"recording"};
    renderWorldEachFrame();
    getGpu().setRecordingWrites(true);
    fixture.frames(3);

    const math::DVec3 offset{64.0, 0.0, 0.0};
    world->setOrigin(world->getOrigin() + offset);
    camera.shiftOrigin(offset);
    fixture.frames(1);
    EXPECT_TRUE(effect->history);
    EXPECT_EQ(effect->previousViewMatrix, effect->viewMatrix);
    EXPECT_EQ(getRecordFloats(1, kPlaceFloat), (std::vector<float>{36.0F}));
    EXPECT_EQ(getRecordFloats(1, kPreviousPlaceFloat), (std::vector<float>{36.0F}));
}

// The frames in a row that a view holds still start over when a material, the visibility of an instance, the camera, a light, the pixels of a texture or the draw range of a mesh that the view reads change, and never count while the view reads a render target, which the GPU may draw in any frame, so a view that keeps its image never hides a change.
TEST_F(Renderer3DTest, StartsItsStillFramesOverWhenWhatTheViewDrawsChanges) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    graphics::Device& graphics = fixture.engine().getGraphics();
    const graphics::Texture painted = graphics.createDynamicTexture(2, 2, math::Color::white());
    Material3D material = Material3D::create({.baseColorTexture = painted});
    const MeshInstance3D instance = addAt({}, material);
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient}));
    const LightInstance3D sun = world->addLight({.direction = {0.0F, -1.0F, 0.0F}});
    camera.effects = {"recording"};
    const graphics::RenderTarget drawn = graphics.createRenderTarget(2, 2);
    bool drawsTarget = false;
    drawWithTarget(drawn, drawsTarget);
    fixture.frames(3);
    ASSERT_EQ(effect->stillFrames, 2U);

    Material3D::Options options = material.getOptions();
    options.roughness = 0.9F;
    material.setOptions(options);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 1U);

    world->setVisible(instance, false);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    world->setVisible(instance, true);
    fixture.frames(2);
    EXPECT_EQ(effect->stillFrames, 1U);

    camera.exposure = 2.0F;
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 1U);

    lighting3d::Light3D sunOptions = world->getLight(sun);
    sunOptions.lightShafts = true;
    world->setLight(sun, sunOptions);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);

    const std::vector<std::uint8_t> black(16, 0);
    graphics.updateTexture(painted, black);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);

    mesh.setDrawRange(Mesh3D::DrawRange{.firstIndex = 0, .indexCount = 3});
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 1U);

    world->removeLight(sun);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);

    options.baseColorTexture = drawn.getTexture();
    material.setOptions(options);
    fixture.frames(3);
    EXPECT_EQ(effect->stillFrames, 2U);
    drawsTarget = true;
    fixture.frames(3);
    EXPECT_EQ(effect->stillFrames, 0U);
}

// The depth of the background hides surfaces, so new distances start the still frames over as a new image does.
TEST_F(Renderer3DTest, StartsItsStillFramesOverWhenTheDepthOfTheBackgroundChanges) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    graphics::Device& graphics = fixture.engine().getGraphics();
    camera.background.depth = graphics.createDynamicDistanceTexture(2, 2, std::vector<std::uint16_t>(4, math::HalfFloat::fromFloat(2.0F)));
    static_cast<void>(addAt({}, Material3D::create()));
    camera.effects = {"recording"};
    renderWorldEachFrame();
    fixture.frames(3);
    ASSERT_EQ(effect->stillFrames, 2U);

    const std::vector<std::uint8_t> nearer(8, 0);
    graphics.updateTexture(camera.background.depth, nearer);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
}

// A view of a group camera takes the draws of the first view of the group, and its still frames start over with every change of what they draw too.
TEST_F(Renderer3DTest, StartsTheStillFramesOfAViewOfAGroupOverWhenWhatItDrawsChanges) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    Material3D material = Material3D::create();
    static_cast<void>(addAt({}, material));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient}));

    Camera3D left = camera;
    left.viewport = {0.0F, 0.0F, 0.5F, 1.0F};
    Camera3D right = camera;
    right.viewport = {0.5F, 0.0F, 0.5F, 1.0F};
    right.effects = {"recording"};
    const std::array<const Camera3D*, 2> eyes{&left, &right};
    const graphics::RenderTarget drawn = fixture.engine().getGraphics().createRenderTarget(2, 2);
    // clang-format off
    drawEachFrame([this, &eyes, &drawn](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(drawn);
        engine.getFrameComposer().endCapture();
        getRenderer().renderGroup(world, camera, eyes);
    });
    // clang-format on
    fixture.frames(3);
    ASSERT_EQ(effect->stillFrames, 2U);

    Material3D::Options options = material.getOptions();
    options.roughness = 0.9F;
    material.setOptions(options);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 1U);

    options.baseColorTexture = drawn.getTexture();
    material.setOptions(options);
    fixture.frames(3);
    EXPECT_EQ(effect->stillFrames, 0U);
}

// A view holds still while the app sets a light and the options of a material to what they hold in every frame, as a lamp that follows a still object does, and starts its still frames over once a value changes.
TEST_F(Renderer3DTest, HoldsAViewStillWhileTheAppSetsWhatItAlreadyDraws) {
    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    Material3D material = Material3D::create({.roughness = 0.4F});
    static_cast<void>(addAt({}, material));
    const LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 1.0F, 1.0F}});
    lighting3d::Light3D lampOptions = world->getLight(lamp);
    Material3D::Options materialOptions = material.getOptions();
    camera.effects = {"recording"};
    // clang-format off
    drawEachFrame([&](core::Engine& engine) {
        world->setLight(lamp, lampOptions);
        material.setOptions(materialOptions);
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    });
    // clang-format on
    fixture.frames(4);
    EXPECT_EQ(effect->stillFrames, 3U);

    lampOptions.position = {0.0F, 1.5F, 1.0F};
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 1U);

    materialOptions.roughness = 0.6F;
    fixture.frames(1);
    EXPECT_EQ(effect->stillFrames, 0U);
}

// A view holds still while the time of its world goes on when no shader of its surfaces reads the time, as the shader of blended particles, and starts its still frames over in every frame while a surface whose shader moves with the time, as the foliage in the wind, shows in it.
TEST_F(Renderer3DTest, HoldsAViewStillWhileTheTimeGoesOnUnlessAShaderOfItReadsTheTime) {
    ASSERT_TRUE(fixture.readShaders3D());
    const graphics3d::Shaders3D& shaders = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    const graphics::Shader particle = shaders.getSurface("particle");
    const graphics::Shader foliage = shaders.getSurface("foliage");
    EXPECT_FALSE(particle.readsUniform("haylen_view_time"));
    EXPECT_FALSE(particle.readsUniform("haylen_draw_time"));
    EXPECT_TRUE(particle.readsUniform("haylen_view_projection"));
    EXPECT_TRUE(foliage.readsUniform("haylen_view_time"));
    EXPECT_TRUE(std::ranges::is_sorted(foliage.getReadUniforms()));

    const auto effect = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.reflections = true}, ViewEffect3D::Needs{.motion = true});
    const core::Connection connection = getRenderer().addEffect("recording", effect);
    MeshData3D quad;
    quad.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
    quad.normals.assign(4, {0.0F, 0.0F, 1.0F});
    quad.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    quad.indices = {0, 1, 2, 0, 2, 3};
    const Mesh3D panel = Mesh3D::create(fixture.engine().getGraphics(), quad);
    Material3D::Options blended{.alphaMode = Material3D::AlphaMode::Blend};
    blended.shader = particle;
    static_cast<void>(world->add({.mesh = panel, .materials = {Material3D::create(blended)}}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient}));
    camera.effects = {"recording"};
    renderWorldEachFrame();
    fixture.frames(4);
    EXPECT_EQ(effect->stillFrames, 3U);

    Material3D::Options opaque;
    opaque.shader = foliage;
    static_cast<void>(world->add({.mesh = panel, .materials = {Material3D::create(opaque)}, .transform = placedAt({1.0F, 0.0F, 0.0F})}));
    fixture.frames(3);
    EXPECT_EQ(effect->stillFrames, 0U);
}

// The first three directional, spot and point lights of a view that ask for contact shadows reach the effects that write the channels of contact shadows, and no light reaches an effect of a view whose effects write none.
TEST_F(Renderer3DTest, HandsTheLightsWithContactShadowsToTheEffectsThatWriteThem) {
    using Mask = gpu::Device::ColorMask;
    const auto contact = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = static_cast<Mask>(static_cast<std::uint8_t>(Mask::Green) | static_cast<std::uint8_t>(Mask::Blue) | static_cast<std::uint8_t>(Mask::Alpha))});
    const auto occlusion = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{.occlusion = Mask::Red});
    const core::Connection contactConnection = getRenderer().addEffect("contact", contact);
    const core::Connection occlusionConnection = getRenderer().addEffect("occlusion", occlusion);
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    for (int index = 0; index < 4; ++index) {
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .contactShadows = true}));
    }

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .contactShadows = true}));
    camera.effects = {"contact"};
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(contact->contactLights, 3U);

    camera.effects = {"occlusion"};
    fixture.frames(1);
    EXPECT_EQ(occlusion->contactLights, 0U);
}

// The lights that cast their shadows as volumes or onto a plane take no tile of the atlas: the view starts the occlusion image at full light, copies the depth of its G-buffer for the volumes, and marks and lowers the shadows of each light in two passes, in a frame that repeats them without allocating more than an empty frame.
TEST_F(Renderer3DTest, CastsVolumesAndPlanarShadowsThroughTheStencilOfTheViewWithoutAllocating) {
    const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}), {.shadowVolume = true});
    static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create()}, .transform = placedAt({0.0F, 0.0F, 0.0F})}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .castsShadows = true, .shadowMethod = lighting3d::Light3D::ShadowMethod::Volume}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 4.0F, 0.0F}, .castsShadows = true, .shadowMethod = lighting3d::Light3D::ShadowMethod::Planar, .shadowPlane = math::Plane3D::fromNormal({0.0F, 1.0F, 0.0F}, -0.5F)}));
    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) { getRenderer().render(world, camera); });
    // clang-format on
    EXPECT_EQ(drawn, empty);

    const std::vector<std::string> groups = getPassGroups();
    EXPECT_EQ(std::ranges::count(groups, "haylen-view3d/haylen-effects3d"), 6);
    EXPECT_EQ(std::ranges::count(groups, "haylen-view3d/haylen-shadows3d"), 0);
}

// An effect that the device cannot run stays out of the views and one that runs another way runs, and the log says each once why.
TEST_F(Renderer3DTest, LeavesOutTheEffectsThatTheDeviceCannotRunAndSaysWhyOnce) {
    const auto missing = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{});
    missing->support = {.state = ViewEffect3D::Support::State::Unsupported, .reason = "It needs a device of tomorrow."};
    const auto other = std::make_shared<RecordingEffect>(ViewEffect3D::Outputs{});
    other->support = {.state = ViewEffect3D::Support::State::Fallback, .reason = "It takes a simpler way."};
    const core::Connection missingConnection = getRenderer().addEffect("missing", missing);
    const core::Connection otherConnection = getRenderer().addEffect("other", other);
    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    });
    // clang-format on
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    camera.effects = {"missing", "other"};
    renderWorldEachFrame();
    fixture.frames(3);
    EXPECT_EQ(missing->runs, 0);
    EXPECT_EQ(other->runs, 3);
    const std::span<const Degradation3D> degraded = getRenderer().getDegradations();
    ASSERT_EQ(degraded.size(), 2U);
    EXPECT_EQ(degraded[0].name, "missing");
    EXPECT_EQ(degraded[1].name, "other");
    EXPECT_EQ(degraded[1].reason, "It takes a simpler way.");
    EXPECT_EQ(degraded[1].count, 1U);
    ASSERT_EQ(warnings.size(), 2U);
    EXPECT_TRUE(warnings[0].ends_with("The effect of 3D views \"missing\" does not run on this device. It needs a device of tomorrow.")) << warnings[0];
    EXPECT_TRUE(warnings[1].ends_with("The effect of 3D views \"other\" runs another way on this device. It takes a simpler way.")) << warnings[1];
}

// A camera draws through the tone mapping it names, one of the engine or a shader of the app that an owner keeps, while a name that nobody added, a blocked connection, a name of the engine and a shader that is no tone mapping are refused.
TEST_F(Renderer3DTest, DrawsThroughTheToneMappingThatItsCameraNames) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const graphics::Shader soft = graphics::Shader::parse(test::MaterialShaders::softTone(), "soft.shader");
    camera.post.toneMapping = "soft";
    std::string refusal;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        try {
            getRenderer().render(world, camera);
        } catch (const std::invalid_argument& error) {
            refusal = error.what();
        }
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(refusal, "No tone mapping of 3D views has the name \"soft\". Add the tone mapping with \"addToneMapping\" before a camera names it.");

    std::optional<core::LifetimeSource> owner{std::in_place};
    core::Connection connection = getRenderer().addToneMapping("soft", soft, owner->getLifetime());
    refusal.clear();
    fixture.frames(1);
    EXPECT_TRUE(refusal.empty()) << refusal;
    EXPECT_EQ(getRenderer().getStats().views, 1U);

    connection.setBlocked(true);
    fixture.frames(1);
    EXPECT_EQ(refusal, "The tone mapping of 3D views \"soft\" is blocked. Unblock its connection before a camera names it.");

    owner.reset();
    fixture.frames(1);
    EXPECT_EQ(refusal, "No tone mapping of 3D views has the name \"soft\". Add the tone mapping with \"addToneMapping\" before a camera names it.");

    // Every curve of the engine draws through the same extension point.
    for (const char* curve : {"agx", "aces", "reinhard", "cineon", "neutral", "none"}) {
        camera.post.toneMapping = curve;
        refusal.clear();
        fixture.frames(1);
        EXPECT_TRUE(refusal.empty()) << curve << ": " << refusal;
    }

    EXPECT_THROW(static_cast<void>(getRenderer().addToneMapping("agx", soft)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getRenderer().addToneMapping("", soft)), std::invalid_argument);
    try {
        static_cast<void>(getRenderer().addToneMapping("tint", graphics::Shader::parse(test::MaterialShaders::tint(), "tint.shader")));
        ADD_FAILURE() << "A material became a tone mapping.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "The shader of the tone mapping of 3D views \"tint\" holds no variant of one program with the features of a color table, an automatic exposure, added light, a layer of a pair of eyes and the light of surfaces without tone mapping. Compile a source that includes \"haylen/3d/output3d.glsl\", which makes the thirty-two variants of a tone mapping.");
    }
}

// A surface reads every channel of the occlusion image, so the first effect that writes some of them starts the others at full light, and the effects after it keep what they find.
TEST_F(Renderer3DTest, StartsTheOcclusionImageOfAFrameAtFullLight) {
    static_cast<void>(addAt({}, Material3D::create()));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .castsShadows = false, .contactShadows = true}));
    drawEachFrame([&](core::Engine&) { getRenderer().render(world, camera); });
    const std::array<std::pair<std::string_view, std::string_view>, 2> writers{{{"ambientOcclusion", "haylen-occlusion3d-upsample-pass"}, {"contactShadows", "haylen-contact3d-apply-pass"}}};
    for (const std::size_t first : {0U, 1U}) {
        camera.effects = {std::string(writers[first].first), std::string(writers[1 - first].first)};
        fixture.frames(3);
        std::map<std::string, const gpu::NullDevice::PassRecord*, std::less<>> passes;
        for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
            passes.emplace(pass.label, &pass);
        }

        const gpu::NullDevice::PassRecord& opening = *passes.at(std::string(writers[first].second));
        EXPECT_EQ(opening.load, gpu::Device::Load::Clear) << writers[first].first;
        EXPECT_EQ(opening.clear, math::Color::white()) << writers[first].first;
        EXPECT_EQ(passes.at(std::string(writers[1 - first].second))->load, gpu::Device::Load::Keep) << writers[1 - first].first;
    }
}

// The built-in effects of the screen, the ambient occlusion alone in one view and every effect with a light of contact shadows in another, run in a frame that repeats them without allocating more than an empty frame.
TEST_F(Renderer3DTest, RunsTheAmbientOcclusionInAFrameThatRepeatsWithoutAllocating) {
    for (int index = 0; index < 10; ++index) {
        static_cast<void>(addAt({static_cast<float>(index) * 0.3F - 1.5F, 0.0F, 0.0F}, Material3D::create()));
    }

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .contactShadows = true}));
    camera.effects = {"ambientOcclusion"};
    Camera3D side = camera;
    side.effects = {"ambientOcclusion", "contactShadows", "screenReflections", "screenGlobalIllumination"};
    side.viewport = {0.75F, 0.0F, 0.25F, 0.25F};
    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) {
        getRenderer().render(world, camera);
        getRenderer().render(world, side, {.order = 1});
    });
    // clang-format on
    EXPECT_EQ(drawn, empty);
    EXPECT_EQ(getRenderer().getStats().effects, 5U);
}

// A still view with the ambient occlusion of horizons settles once their history gathered every pattern of its noise, `ViewEffect3D::kNoiseFrames` frames after its first one, and then keeps its result, so a tile of a capture waits for those frames.
TEST_F(Renderer3DTest, SettlesTheHistoryOfTheAmbientOcclusionOnceItGatheredEveryPatternOfItsNoise) {
    static_cast<void>(addAt({}, Material3D::create()));
    camera.effects = {"ambientOcclusion"};
    renderWorldEachFrame();
    fixture.frames(1);
    ASSERT_TRUE(getRenderer().isSettling());

    std::uint64_t frames = 1;
    while (getRenderer().isSettling() && frames < static_cast<std::uint64_t>(Renderer3D::kMaxTileFrames)) {
        fixture.frames(1);
        ++frames;
    }

    EXPECT_FALSE(getRenderer().isSettling());
    EXPECT_EQ(frames, ViewEffect3D::kNoiseFrames + 1);
}

// An instance draws only between its least and most distance from the camera, and the instances past them count as culled by distance.
TEST_F(Renderer3DTest, SkipsInstancesOutsideTheirDrawDistance) {
    const Material3D material = Material3D::create();
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, material));
    const MeshInstance3D near = addAt({0.5F, 0.0F, 0.0F}, material);
    world->setDrawDistance(near, 0.0F, 5.0F);
    const MeshInstance3D far = addAt({-0.5F, 0.0F, 0.0F}, material);
    world->setDrawDistance(far, 20.0F, std::numeric_limits<float>::infinity());
    renderWorldEachFrame();
    fixture.frames(1);

    const Renderer3D::Stats& stats = getRenderer().getStats();
    EXPECT_EQ(stats.instances, 1U);
    EXPECT_EQ(stats.distanceCulled, 2U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
}

// An occluder between the camera and an instance hides it only while the whole sphere of the instance lies behind it, and only from the cameras that see its layers.
TEST_F(Renderer3DTest, SkipsInstancesWhollyBehindAnOccluder) {
    const Material3D material = Material3D::create();
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, material));
    static_cast<void>(addAt({1.5F, 0.0F, 0.0F}, material));
    static_cast<void>(addAt({3.9F, 0.0F, 0.0F}, material));
    const OccluderInstance3D wall = world->addOccluder({.transform = placedAt({0.0F, 0.0F, 5.0F}), .size = {4.0F, 4.0F}});
    renderWorldEachFrame();
    fixture.frames(1);

    EXPECT_EQ(getRenderer().getStats().occlusionCulled, 2U);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);

    world->setOccluder(wall, {.transform = placedAt({0.0F, 0.0F, 5.0F}), .size = {4.0F, 4.0F}, .layers = 2});
    camera.layers = 1;
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().occlusionCulled, 0U);
    EXPECT_EQ(getRenderer().getStats().instances, 3U);

    world->removeOccluder(wall);
    camera.layers = 0xFFFFFFFFU;
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().occlusionCulled, 0U);
}

// An instance with an outline, whose hidden part shows, and the instances of a pass over every surface draw behind an occluder too.
TEST_F(Renderer3DTest, KeepsTheInstancesThatShowThroughAnOccluder) {
    const Material3D material = Material3D::create();
    const MeshInstance3D hero = addAt({0.0F, 0.0F, 0.0F}, material);
    static_cast<void>(world->addOccluder({.transform = placedAt({0.0F, 0.0F, 5.0F}), .size = {4.0F, 4.0F}}));
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().occlusionCulled, 1U);

    world->setOutline(hero, RenderWorld3D::Outline{});
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().occlusionCulled, 0U);

    world->setOutline(hero, std::nullopt);
    const core::Connection pass = getRenderer().addPass("xray", {.material = material, .point = Renderer3D::PassOptions::Point::Overlay, .layers = 1});
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().occlusionCulled, 0U);
}

// The level of detail follows the share of the view that the instance takes, scaled by its bias, and changes only once the share passes the screen size of the level by the margin around it.
TEST_F(Renderer3DTest, PicksTheLevelOfDetailWithAMarginAroundEachScreenSize) {
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2};
    data.lods = {{.screenSize = 0.5F, .submeshes = {{.firstIndex = 0, .indexCount = 3}}}};
    const Mesh3D detailed = Mesh3D::create(fixture.engine().getGraphics(), data);
    const MeshInstance3D instance = world->add({.mesh = detailed, .materials = {Material3D::create()}});
    const float share = detailed.getSphere().radius * camera.getProjectionMatrix({1.0F, 1.0F}, math::Mat4::DepthRange::ZeroToOne, false).get(1, 1) / 10.0F;
    camera.lodFadeDuration = 0.0F;
    renderWorldEachFrame();

    world->setLodBias(instance, 0.25F / share);
    fixture.frames(1);
    EXPECT_EQ(world->getLodLevel(instance), 1U);
    EXPECT_EQ(getRenderer().getStats().lodDraws, 1U);

    world->setLodBias(instance, 0.52F / share);
    fixture.frames(1);
    EXPECT_EQ(world->getLodLevel(instance), 1U);

    world->setLodBias(instance, 0.6F / share);
    fixture.frames(1);
    EXPECT_EQ(world->getLodLevel(instance), 0U);
    EXPECT_EQ(getRenderer().getStats().lodDraws, 0U);

    world->setLodBias(instance, 0.48F / share);
    fixture.frames(1);
    EXPECT_EQ(world->getLodLevel(instance), 0U);
}

// A change of level draws both levels for its duration and ends with the level that came. The instance keeps the level it had while the programs that leave points out compile, so the view never misses a surface, and a cut of the camera changes the level at once.
TEST_F(Renderer3DTest, DrawsBothLevelsOfDetailWhileOneTakesThePlaceOfTheOther) {
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2};
    data.lods = {{.screenSize = 0.5F, .submeshes = {{.firstIndex = 0, .indexCount = 3}}}};
    const MeshInstance3D instance = world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data), .materials = {Material3D::create()}});
    world->setLodBias(instance, 100.0F);
    renderWorldEachFrame();
    fixture.frames(2);
    ASSERT_EQ(getGpu().getLastFrame().passes[0].draws, 1);

    getGpu().holdPipelines(true);
    world->setLodBias(instance, 0.01F);
    fixture.frames(3);
    EXPECT_EQ(world->getLodLevel(instance), 0U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
    EXPECT_EQ(getRenderer().getStats().waitingDraws, 0U);

    getGpu().holdPipelines(false);
    fixture.frames(2);
    EXPECT_EQ(world->getLodLevel(instance), 1U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);
    EXPECT_TRUE(getRenderer().isSettling());

    fixture.frames(20);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
    EXPECT_EQ(getRenderer().getStats().lodDraws, 1U);
    EXPECT_FALSE(getRenderer().isSettling());

    world->setLodBias(instance, 100.0F);
    camera.cut();
    fixture.frames(1);
    EXPECT_EQ(world->getLodLevel(instance), 0U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
}

// A group shows its parts up close and its joined mesh from far away, with a group inside it that shows its own levels only while the outer one shows it. A change draws both levels for its duration.
TEST_F(Renderer3DTest, ShowsOneLevelOfAGroupAtATimeAndFadesBetweenThem) {
    const Mesh3D cube = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    const Material3D material = Material3D::create();
    const LodGroups3D::Options near{.screenSizes = {0.5F}, .lodBias = 1000.0F};
    const LodGroups3D::Options distant{.screenSizes = {0.5F}, .lodBias = 0.001F};
    const LodGroup3D block = world->addLodGroup(near);
    const LodGroup3D house = world->addLodGroup({.screenSizes = {0.5F}, .lodBias = 1000.0F, .lodGroup = block});
    const MeshInstance3D wall = world->add({.mesh = cube, .materials = {material}, .lodGroup = house});
    const MeshInstance3D plain = world->add({.mesh = cube, .materials = {material}, .lodGroup = house, .lodGroupLevel = 1});
    const MeshInstance3D joined = world->add({.mesh = cube, .materials = {material}, .lodGroup = block, .lodGroupLevel = 1});
    renderWorldEachFrame();
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);
    EXPECT_EQ(world->getLodGroupLevel(block), 0U);

    // Only the members that show cast shadows.
    const RenderWorld3D::Instances instances = world->getInstances();
    EXPECT_FALSE(instances.getMember(0)->leftOut);
    EXPECT_TRUE(instances.getMember(1)->leftOut);
    EXPECT_TRUE(instances.getMember(2)->leftOut);

    world->setLodGroup(block, distant);
    ASSERT_TRUE(fixture.frameUntil([&] { return world->getLodGroupLevel(block) == 1; })) << "The group never changed its level.";
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);
    EXPECT_TRUE(getRenderer().isSettling());
    fixture.frames(20);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
    EXPECT_FALSE(getRenderer().isSettling());
    EXPECT_TRUE(world->getInstances().getMember(0)->leftOut);
    EXPECT_FALSE(world->getInstances().getMember(2)->leftOut);

    camera.lodFadeDuration = 0.0F;
    world->setLodGroup(block, near);
    world->setLodGroup(house, {.screenSizes = {0.5F}, .lodBias = 0.001F, .lodGroup = block});
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);
    EXPECT_EQ(world->getLodGroupLevel(house), 1U);
    world->remove(plain);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 0U);

    world->removeLodGroup(house);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);
    EXPECT_TRUE(world->contains(wall));
    EXPECT_TRUE(world->contains(joined));
}

// A last level without submeshes draws nothing while the instance covers less than its screen size, and the instance keeps that level, so it casts no shadow either.
TEST_F(Renderer3DTest, DrawsNothingAtALastLevelOfDetailWithoutSubmeshes) {
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2};
    data.lods = {{.screenSize = 0.5F, .submeshes = {{.firstIndex = 0, .indexCount = 3}}}, {.screenSize = 0.2F, .submeshes = {}}};
    const Mesh3D detailed = Mesh3D::create(fixture.engine().getGraphics(), data);
    const MeshInstance3D instance = world->add({.mesh = detailed, .materials = {Material3D::create()}});
    const float share = detailed.getSphere().radius * camera.getProjectionMatrix({1.0F, 1.0F}, math::Mat4::DepthRange::ZeroToOne, false).get(1, 1) / 10.0F;
    camera.lodFadeDuration = 0.0F;
    renderWorldEachFrame();

    world->setLodBias(instance, 0.1F / share);
    fixture.frames(1);
    EXPECT_EQ(world->getLodLevel(instance), 2U);
    EXPECT_EQ(getRenderer().getStats().instances, 0U);

    world->setLodBias(instance, 0.3F / share);
    fixture.frames(1);
    EXPECT_EQ(world->getLodLevel(instance), 1U);
    EXPECT_EQ(getRenderer().getStats().instances, 1U);
}

// The share of an instance is measured on the narrower side of the view, so a tall view and a wide view that see the same angle across their narrower side pick the same level, where the height of the tall view alone would pick a coarser one.
TEST_F(Renderer3DTest, PicksTheSameLevelOfDetailInTallAndWideViewsOfOneNarrowerAngle) {
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2};
    data.lods = {{.screenSize = 0.5F, .submeshes = {{.firstIndex = 0, .indexCount = 3}}}};
    const Mesh3D detailed = Mesh3D::create(fixture.engine().getGraphics(), data);
    const MeshInstance3D instance = world->add({.mesh = detailed, .materials = {Material3D::create()}});
    const float share = detailed.getSphere().radius * camera.getProjectionMatrix({1.0F, 1.0F}, math::Mat4::DepthRange::ZeroToOne, false).get(1, 1) / 10.0F;
    world->setLodBias(instance, 0.7F / share);
    renderWorldEachFrame();

    camera.fovAxis = Camera3D::FovAxis::Vertical;
    fixture.frames(1);
    EXPECT_EQ(world->getLodLevel(instance), 0U);

    camera.viewport = {0.0F, 0.0F, 0.2F, 1.0F};
    camera.fovAxis = Camera3D::FovAxis::Horizontal;
    fixture.frames(1);
    EXPECT_EQ(world->getLodLevel(instance), 0U);
    EXPECT_EQ(getRenderer().getStats().lodDraws, 0U);
}

// The camera effects draw their passes over the passes that the G-buffer they read takes: the lens one pass, the depth of field four, the motion blur four, of which three measure its tiles, and the radial blur one, while reduced motion leaves the blurs that move without a pass.
TEST_F(Renderer3DTest, DrawsTheCameraEffectsAndSkipsTheBlursThatMoveUnderReducedMotion) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const core::Connection depthConnection = getRenderer().addPostEffect("readsDepth", std::make_shared<RecordingPostEffect>(PostEffect3D::Needs{.depth = true}, false));
    const core::Connection motionConnection = getRenderer().addPostEffect("readsMotion", std::make_shared<RecordingPostEffect>(PostEffect3D::Needs{.motion = true}, false));
    renderWorldEachFrame();
    // clang-format off
    const auto passesWith = [this](std::vector<Camera3D::PostEffect> effects) {
        camera.post.effects = std::move(effects);
        fixture.frames(1);
        return getGpu().getLastFrame().passes.size();
    };
    // clang-format on

    const PostSettings3D vignette = PostSettings3D::of(Lens3D::Options{.vignette = 0.5F});
    const std::size_t plain = passesWith({});
    const std::size_t depth = passesWith({{"readsDepth"}});
    const std::size_t motion = passesWith({{"readsMotion"}});
    EXPECT_EQ(passesWith({{.name = "lens", .settings = vignette}}), plain + 1U);
    EXPECT_EQ(passesWith({{"depthOfField"}}), depth + 4U);
    EXPECT_EQ(passesWith({{"radialBlur"}}), plain + 1U);
    EXPECT_EQ(passesWith({{"motionBlur"}}), motion + 4U);

    fixture.device().setAccessibilitySettings({.reducedMotion = true});
    EXPECT_EQ(passesWith({{"motionBlur"}}), motion);
    EXPECT_EQ(passesWith({{"radialBlur"}}), plain);
    EXPECT_EQ(passesWith({{.name = "lens", .settings = vignette}}), plain + 1U);
}

// The flash reduction measures the view, limits its cells and dims its pixels in three passes, only while the person asked the system for less motion or its options ask for it always, and settles once a view that holds still showed its light. The color vision takes one pass, and none for normal vision.
TEST_F(Renderer3DTest, ReducesFlashesUnderReducedMotionAndShowsTheColorVision) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    renderWorldEachFrame();
    // clang-format off
    const auto passesWith = [this](std::vector<Camera3D::PostEffect> effects) {
        camera.post.effects = std::move(effects);
        fixture.frames(1);
        return getGpu().getLastFrame().passes.size();
    };
    // clang-format on

    const PostSettings3D always = PostSettings3D::of(FlashReduction3D::Options{.always = true});
    const PostSettings3D corrected = PostSettings3D::of(ColorVision3D::Options{.vision = graphics::ColorVision::Kind::Deuteranopia, .correct = true});
    const std::size_t plain = passesWith({{"colorVision"}});
    EXPECT_EQ(passesWith({{"flashReduction"}}), plain);
    EXPECT_EQ(passesWith({{.name = "flashReduction", .settings = always}}), plain + 3U);
    EXPECT_EQ(passesWith({{.name = "colorVision", .settings = corrected}}), plain + 1U);

    fixture.device().setAccessibilitySettings({.reducedMotion = true});
    EXPECT_EQ(passesWith({{"flashReduction"}}), plain + 3U);

    EXPECT_THROW(FlashReduction3D::Options{.maxRise = 0.0F}.check(), std::invalid_argument);
    EXPECT_THROW(FlashReduction3D::Options{.maxRise = std::numeric_limits<float>::infinity()}.check(), std::invalid_argument);
}

// A batched instance draws every copy in one draw call, and one whose batch is empty draws nothing.
TEST_F(Renderer3DTest, DrawsEveryCopyOfABatchInOneDraw) {
    const Material3D material = Material3D::create();
    const MeshInstance3D batched = addAt({0.0F, 0.0F, 0.0F}, material);
    std::vector<math::Mat4> copies;
    for (int copy = 0; copy < 100; ++copy) {
        copies.push_back(placedAt({static_cast<float>(copy % 10) - 5.0F, static_cast<float>(copy / 10) - 5.0F, 0.0F}));
    }

    world->setBatch(batched, copies);
    renderWorldEachFrame();
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
    EXPECT_EQ(getRenderer().getStats().triangles, copies.size() * mesh.getIndexCount() / 3);

    world->setBatch(batched, std::span<const math::Mat4>());
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 0);
}

// Each part of a large batch draws at the level of its own distance. While the camera flies over it, many parts change their level at moments of their own, and the batch still takes a bounded count of draws, one for each level once the camera rests, and allocates nothing then.
TEST_F(Renderer3DTest, DrawsEachPartOfABatchAtItsOwnLevelInABoundedCountOfDraws) {
    // The draws of a level: the parts that stay, and three steps of the parts that come and of those that leave.
    constexpr int kLevelDraws = 7;
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2, 2, 1, 3};
    data.submeshes = {{.firstIndex = 0, .indexCount = 6}};
    data.lods = {{.screenSize = 0.02F, .submeshes = {{.firstIndex = 0, .indexCount = 3}}}};
    const MeshInstance3D field = world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data), .materials = {Material3D::create()}});
    std::vector<math::Mat4> copies;
    for (int copy = 0; copy < 4096; ++copy) {
        copies.push_back(placedAt({static_cast<float>(copy % 64) - 32.0F, -4.0F, static_cast<float>(copy / 64) * -3.0F}));
    }

    world->setBatch(field, copies);
    world->setCulled(field, false);
    camera.farPlane = 1000.0F;
    renderWorldEachFrame();
    fixture.frames(2);
    EXPECT_EQ(world->getLodLevel(field), 0U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);
    EXPECT_GT(getRenderer().getStats().triangles, copies.size());
    EXPECT_LT(getRenderer().getStats().triangles, copies.size() * 2);

    int most = 0;
    for (int frame = 0; frame < 60; ++frame) {
        camera.position.z -= 1.5F;
        fixture.frames(1);
        most = std::max(most, getGpu().getLastFrame().passes[0].draws);
    }

    EXPECT_GT(most, 2) << "The parts that change their level fade.";
    EXPECT_LE(most, kLevelDraws * 2);

    fixture.frames(60);
    EXPECT_FALSE(getRenderer().isSettling());
    EXPECT_LE(getGpu().getLastFrame().passes[0].draws, 2);

    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) { getRenderer().render(world, camera); });
    // clang-format on
    EXPECT_EQ(drawn, empty);
}

// The GPU tests the copies of a large batch by the frustum, and by the depth of the large opaque surfaces of the view once one of them may hide copies, and the batch draws the copies that it kept in one indirect draw. A camera without the culling of occluders and an instance without any culling leave the tests out.
TEST_F(Renderer3DTest, CullsTheCopiesOfALargeBatchOnTheGpu) {
    const Material3D material = Material3D::create();
    const MeshInstance3D batched = addAt({0.0F, 0.0F, -4.0F}, material);
    std::vector<math::Mat4> copies;
    for (int copy = 0; copy < 1000; ++copy) {
        copies.push_back(placedAt({static_cast<float>(copy % 40) - 20.0F, static_cast<float>(copy / 40) - 12.0F, 0.0F}));
    }

    world->setBatch(batched, copies);
    renderWorldEachFrame();

    // The first frame also lists the lights of the clusters, which later frames keep.
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastFrame().dispatches, 1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].indirectDraws, 1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
    EXPECT_EQ(getRenderer().getStats().testedCopies, 1000U);

    // The wall draws its depth in a pass before the view, whose image takes the pyramid in a dispatch for each level.
    static_cast<void>(addAt({0.0F, 0.0F, 2.0F}, Material3D::create()));
    fixture.frames(1);
    const std::size_t passes = getGpu().getLastFrame().passes.size();
    ASSERT_GE(passes, 2U);
    EXPECT_GT(getGpu().getLastFrame().dispatches, 1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);
    EXPECT_EQ(getGpu().getLastFrame().passes[1].draws, 2);
    EXPECT_EQ(getRenderer().getStats().testedCopies, 1000U);

    camera.occlusionCulling = false;
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), passes - 1);
    EXPECT_EQ(getGpu().getLastFrame().dispatches, 1);

    world->setCulled(batched, false);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().dispatches, 0);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].indirectDraws, 0);
    EXPECT_EQ(getRenderer().getStats().testedCopies, 0U);
}

// The views of one frame cull side by side, and each one leaves the copies of its batches to the GPU.
TEST_F(Renderer3DTest, CullsTheCopiesOfEveryViewOfAFrameOnTheGpu) {
    const MeshInstance3D batched = addAt({0.0F, 0.0F, -4.0F}, Material3D::create());
    world->setBatch(batched, std::vector<math::Mat4>(1000, math::Mat4::identity()));
    static_cast<void>(addAt({0.0F, 0.0F, 2.0F}, Material3D::create()));
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        for (int column = 0; column < 6; ++column) {
            Camera3D each = camera;
            each.viewport = {static_cast<float>(column) / 6.0F, 0.0F, 1.0F / 6.0F, 1.0F};
            getRenderer().render(world, each);
        }
    });
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().views, 6U);
    EXPECT_EQ(getRenderer().getStats().testedCopies, 6000U);
}

// A run of many instances goes to the GPU only where a surface may hide them, since the CPU culled it by the frustum, and a frame of equal state allocates nothing.
TEST_F(Renderer3DTest, CullsALargeRunOnTheGpuOnlyBehindOccluders) {
    const Material3D material = Material3D::create();
    for (int index = 0; index < 600; ++index) {
        static_cast<void>(addAt({static_cast<float>(index % 30) * 0.05F - 0.75F, static_cast<float>(index / 30) * 0.05F - 0.5F, -4.0F}, material));
    }

    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().testedCopies, 0U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].indirectDraws, 0);

    static_cast<void>(addAt({0.0F, 0.0F, 2.0F}, Material3D::create()));
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().testedCopies, 600U);
    ASSERT_GE(getGpu().getLastFrame().passes.size(), 2U);
    EXPECT_EQ(getGpu().getLastFrame().passes[1].indirectDraws, 1);

    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) { getRenderer().render(world, camera); });
    // clang-format on
    EXPECT_EQ(drawn, empty);
}

// Mirrored instances and mirrored copies of a batch take draws of their own beside the others, and a world of both draws a frame of equal state without allocating.
TEST_F(Renderer3DTest, DrawsMirroredInstancesAndCopiesApartWithoutAllocating) {
    const math::Mat4 mirror = math::Mat4::compose({}, math::Quat::identity(), {-1.0F, 1.0F, 1.0F});
    const Material3D material = Material3D::create();
    for (int toy = 0; toy < 6; ++toy) {
        const MeshInstance3D instance = addAt({}, material);
        world->setTransform(instance, placedAt({static_cast<float>(toy) - 3.0F, 0.0F, -static_cast<float>(toy)}) * (toy % 2 == 0 ? mirror : math::Mat4::identity()));
    }

    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) { getRenderer().render(world, camera); });
    // clang-format on
    EXPECT_EQ(drawn, empty);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);

    world = std::make_shared<RenderWorld3D>();
    const MeshInstance3D batched = addAt({}, material);
    renderWorldEachFrame();
    getGpu().setRecordingDraws(true);
    const std::array copies{mirror, placedAt({1.0F, 0.0F, 0.0F}), mirror, mirror};
    world->setBatch(batched, copies);
    fixture.frames(2);
    ASSERT_GE(getGpu().getLastDraws().size(), 2U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);
    EXPECT_EQ(getGpu().getLastDraws()[0].instances, 1);
    EXPECT_EQ(getGpu().getLastDraws()[1].instances, 3);

    world->setTransform(batched, mirror);
    fixture.frames(2);
    EXPECT_EQ(getGpu().getLastDraws()[0].instances, 3);
    EXPECT_EQ(getGpu().getLastDraws()[1].instances, 1);
}

// Instances that share a submesh, a mesh and a material draw in one instanced draw of every one of them, whatever order they came in, and so do their shadows, while blended instances keep one draw each. A frame that changes one of them sends its record once more to the stream of the view and nothing else of the stream.
TEST_F(Renderer3DTest, DrawsTheInstancesThatShareASubmeshAMeshAndAMaterialInOneDraw) {
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    const Mesh3D square = Mesh3D::create(fixture.engine().getGraphics(), data);
    const Material3D red = Material3D::create({.baseColor = math::Color::fromHex(0xFFFF0000U)});
    const Material3D blue = Material3D::create({.baseColor = math::Color::fromHex(0xFF0000FFU)});
    const Material3D glass = Material3D::create({.alphaMode = Material3D::AlphaMode::Blend});
    std::vector<int> order(600);
    std::iota(order.begin(), order.end(), 0);
    std::ranges::shuffle(order, std::mt19937(11));
    std::vector<MeshInstance3D> toys;
    for (const int index : order) {
        const math::Vec3 position{static_cast<float>(index % 30) * 0.1F - 1.5F, static_cast<float>(index / 30) * 0.1F - 1.0F, -static_cast<float>(index % 5)};
        const Mesh3D& shape = index % 3 == 2 ? square : mesh;
        toys.push_back(world->add({.mesh = shape, .materials = {index % 3 == 1 ? blue : red}, .transform = placedAt(position)}));
    }

    for (int index = 0; index < 3; ++index) {
        const MeshInstance3D pane = addAt({static_cast<float>(index) - 1.0F, 0.0F, 1.0F}, glass);
        world->setCastsShadows(pane, false);
    }

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 0.0F, 8.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 30.0F, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(1);

    // The tile of the spot light clears in one draw and draws the three runs that cast shadows, and the view draws them and each blended instance, which casts none.
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_GE(frame.passes.size(), 2U);
    EXPECT_EQ(frame.passes[0].draws, 4);
    EXPECT_EQ(frame.passes[0].instances, 601);
    EXPECT_EQ(frame.passes[1].draws, 6);
    EXPECT_EQ(frame.passes[1].instances, 603);
    EXPECT_EQ(getRenderer().getStats().instances, 603U);

    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, 0U);

    // The record of the toy reaches the storage buffer of the world, which the draw of the view reads it from, while the tile of the spot light keeps its shadow, since a color without a change of alpha casts the same, so the view draws in the first pass of the frame.
    world->setTint(toys[0], math::Color::black());
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, Renderer3D::kInstanceRecordSize);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 6);
}

// The meshes of a pool that share a material draw in one indirect draw whatever their number, and so do their shadows, while the meshes of another material, of no pool and of blended surfaces draw apart.
TEST_F(Renderer3DTest, DrawsTheMeshesOfAPoolThatShareAMaterialInOneIndirectDraw) {
    const Material3D red = Material3D::create({.baseColor = math::Color::fromHex(0xFFFF0000U)});
    const Material3D blue = Material3D::create({.baseColor = math::Color::fromHex(0xFF0000FFU)});
    const Material3D glass = Material3D::create({.alphaMode = Material3D::AlphaMode::Blend});
    const MeshPool3D pool = MeshPool3D::create(fixture.engine().getGraphics(), {.attributes = {MeshData3D::Semantic::Position}});
    std::vector<MeshInstance3D> toys;
    for (int index = 0; index < 60; ++index) {
        const Mesh3D shape = makePooled(pool, 0.2F + static_cast<float>(index) * 0.01F);
        const math::Vec3 position{static_cast<float>(index % 10) * 0.3F - 1.5F, static_cast<float>(index / 10) * 0.3F - 1.0F, 0.0F};
        toys.push_back(world->add({.mesh = shape, .materials = {index % 2 == 0 ? red : blue}, .transform = placedAt(position)}));
    }

    // Two more instances of one of the meshes draw in its record.
    static_cast<void>(world->add({.mesh = world->getMesh(toys[0]), .materials = {red}, .transform = placedAt({0.0F, 1.0F, 0.0F})}));
    static_cast<void>(world->add({.mesh = world->getMesh(toys[0]), .materials = {red}, .transform = placedAt({0.0F, 1.2F, 0.0F})}));
    static_cast<void>(addAt({0.0F, -1.2F, 0.0F}, red));
    for (int index = 0; index < 3; ++index) {
        const MeshInstance3D pane = world->add({.mesh = makePooled(pool, 0.5F), .materials = {glass}, .transform = placedAt({static_cast<float>(index) - 1.0F, 0.0F, 1.0F})});
        world->setCastsShadows(pane, false);
    }

    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 0.0F, 8.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 30.0F, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(1);

    // The tile of the light clears in one draw and draws the casters of each material of the pool in one more beside the mesh of no pool, and the view takes one indirect draw for each material of the pool, one draw of the other mesh and one of each pane.
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_GE(frame.passes.size(), 2U);
    EXPECT_EQ(frame.passes[0].indirectDraws, 2);
    EXPECT_EQ(frame.passes[0].draws, 4);
    EXPECT_EQ(frame.passes[1].indirectDraws, 2);
    EXPECT_EQ(frame.passes[1].draws, 6);
    EXPECT_EQ(getRenderer().getStats().instances, 66U);
    EXPECT_EQ(getRenderer().getStats().shadowCasters, 63U);

    // A frame of equal state sends no arguments again.
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, 0U);
}

// The renderer moves the time of a world once for each frame that draws it.
TEST_F(Renderer3DTest, MovesTheTimeOfTheWorldWithTheFramesThatDrawIt) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    world->setTimeScale(2.0F);
    renderWorldEachFrame();
    fixture.frames(3, 0.25);
    EXPECT_NEAR(world->getTime(), 1.5, 1e-6);
}

// A soft surface reads the depth of the opaque surfaces behind it, so its view draws a G-buffer that a view of the same surface with a hard edge skips.
TEST_F(Renderer3DTest, DrawsAGBufferForTheDepthThatSoftSurfacesRead) {
    ASSERT_TRUE(fixture.readShaders3D());
    const graphics3d::Shaders3D& shaders = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    Material3D::Options options{.alphaMode = Material3D::AlphaMode::Blend};
    options.shader = shaders.getSurface("particle");
    Material3D material = Material3D::create(options);
    MeshData3D quad;
    quad.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
    quad.normals.assign(4, {0.0F, 0.0F, 1.0F});
    quad.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    quad.indices = {0, 1, 2, 0, 2, 3};
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), quad), .materials = {material}}));
    renderWorldEachFrame();
    fixture.frames(2);
    const std::size_t hard = getGpu().getLastFrame().passes.size();

    options.softDistance = 0.5F;
    material.setOptions(options);
    fixture.frames(2);
    EXPECT_GT(getGpu().getLastFrame().passes.size(), hard);
}

// The first view of a camera measures its anchors after a G-buffer of its own in a pass of one draw for each anchor, in a frame after something moved and once the read of its last measure landed, and the null device, which draws nothing, leaves their shares as they were.
TEST_F(Renderer3DTest, MeasuresTheAnchorsOfACameraWhenSomethingMoved) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    renderWorldEachFrame();
    fixture.frames(2);
    const std::size_t plain = getGpu().getLastFrame().passes.size();
    const auto measured = [&] { return getGpu().getLastFrame().passes.size() == plain + 2U; };

    const auto anchor = std::make_shared<Anchor3D>(camera, math::Vec3{0.0F, 0.0F, 0.0F}, Anchor3D::Options{.occlusion = Anchor3D::Occlusion::Fade});
    const auto other = std::make_shared<Anchor3D>(camera, math::Vec3{1.0F, 0.0F, 0.0F}, Anchor3D::Options{.occlusion = Anchor3D::Occlusion::Hide});
    getRenderer().addAnchor(anchor);
    getRenderer().addAnchor(other);
    getRenderer().addAnchor(anchor);
    fixture.frames(1);
    ASSERT_TRUE(measured());
    EXPECT_EQ(std::ranges::count(getGpu().getLastFrame().passes, 2, &gpu::NullDevice::PassRecord::draws), 1);
    for (int frame = 0; frame < 10; ++frame) {
        fixture.frames(1);
        EXPECT_FALSE(measured());
    }

    EXPECT_FLOAT_EQ(anchor->getVisibility(), 1.0F);
    anchor->setTarget(math::Vec3{0.0F, 0.5F, 0.0F});
    EXPECT_TRUE(fixture.frameUntil(measured));
    camera.position.x = 0.5F;
    EXPECT_TRUE(fixture.frameUntil(measured));

    // Anchors without occlusion measure nothing, and a removed anchor leaves the renderer.
    anchor->setOptions({});
    other->setOptions({});
    anchor->setTarget(math::Vec3{0.0F, 1.0F, 0.0F});
    for (int frame = 0; frame < 10; ++frame) {
        fixture.frames(1);
        EXPECT_FALSE(measured());
    }

    getRenderer().removeAnchor(*anchor);
    EXPECT_FALSE(getRenderer().hasAnchor(*anchor));
    EXPECT_TRUE(getRenderer().hasAnchor(*other));
    EXPECT_THROW(getRenderer().addAnchor(nullptr), std::invalid_argument);
}

// A frame with anchors that hold still draws what the frame before it drew, so it measures nothing and allocates nothing.
TEST_F(Renderer3DTest, AFrameWithAnchorsThatHoldStillAllocatesNothing) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto anchor = std::make_shared<Anchor3D>(camera, math::Vec3{0.0F, 0.5F, 0.0F}, Anchor3D::Options{.occlusion = Anchor3D::Occlusion::Fade});
    getRenderer().addAnchor(anchor);
    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) {
        getRenderer().render(world, camera);
    });
    // clang-format on
    EXPECT_EQ(drawn, empty);
}

// A skinned and morphed mesh draws through programs of its own, whose vertex stage reads the directory that the record of its instance names in the deformation image of the world, which holds where its palette and its weights lie in this frame and in the frame before. Two figures of one mesh draw as one run, whose stream names their records in the storage buffer of the world, which name a directory each, so each shows its own pose, and a new palette changes the image alone, never the records.
TEST_F(Renderer3DTest, DrawsSkinnedAndMorphedMeshesWithThePaletteAndWeightsOfEachInstance) {
    const Mesh3D deformed = makeDeformed();
    const Material3D material = Material3D::create();
    const MeshInstance3D first = world->add({.mesh = deformed, .materials = {material}, .transform = placedAt({-1.0F, 0.0F, 0.0F})});
    static_cast<void>(addAt({0.0F, 1.0F, 0.0F}, material));
    static_cast<void>(world->add({.mesh = deformed, .materials = {material}, .transform = placedAt({1.0F, 0.0F, 0.0F})}));
    renderWorldEachFrame();
    getGpu().setRecordingWrites(true);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 2);

    // Each figure takes two directory texels, the second with its first vertex among the bent positions and the count of its vertices, and two blocks of seven texels, the three rows of each of its two joints and one texel of weights.
    const std::vector<float> directories = getDirectories(3);
    EXPECT_EQ(directories, (std::vector<float>{0.0F, 0.0F, 16.0F}));
    std::vector<float> run;
    for (const std::uint32_t place : getRunPlaces(2)) {
        run.push_back(directories.at(place));
    }

    std::ranges::sort(run);
    EXPECT_EQ(run, (std::vector<float>{0.0F, 16.0F}));
    std::vector<std::array<float, 4>> texels = getDeformTexels();
    ASSERT_GE(texels.size(), 32U);
    EXPECT_EQ(texels[0], (std::array<float, 4>{2.0F, 2.0F, 8.0F, 8.0F}));
    EXPECT_EQ(texels[1], (std::array<float, 4>{0.0F, 3.0F, 0.0F, 0.0F}));
    EXPECT_EQ(texels[16], (std::array<float, 4>{18.0F, 18.0F, 24.0F, 24.0F}));
    EXPECT_EQ(texels[17], (std::array<float, 4>{3.0F, 3.0F, 0.0F, 0.0F}));
    EXPECT_EQ(texels[2], (std::array<float, 4>{1.0F, 0.0F, 0.0F, 0.0F}));

    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, 0U);

    // A new palette goes into the other block, which the figure shows, while the block it showed gives the motion of the frame before, and only the first row of the image goes to the GPU.
    const std::array palette{math::Mat4::identity(), placedAt({0.0F, 0.5F, 0.0F})};
    world->setPalette(first, palette);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, static_cast<std::size_t>(Mesh3D::kDeformationWidth) * 16);
    texels = getDeformTexels();
    ASSERT_GE(texels.size(), 14U);
    EXPECT_EQ(texels[0], (std::array<float, 4>{9.0F, 2.0F, 15.0F, 8.0F}));
    EXPECT_FLOAT_EQ(texels[13][3], 0.5F);

    // The next frame shows the same block for both frames, which changes the directory alone.
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, static_cast<std::size_t>(Mesh3D::kDeformationWidth) * 16);
    texels = getDeformTexels();
    ASSERT_FALSE(texels.empty());
    EXPECT_EQ(texels[0], (std::array<float, 4>{9.0F, 9.0F, 15.0F, 15.0F}));

    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, 0U);

    // Weights that change with a teleport show no motion.
    const std::array weights{1.0F};
    world->setMorphWeights(first, weights);
    world->teleport(first, placedAt({-1.0F, 1.0F, 0.0F}));
    fixture.frames(1);
    texels = getDeformTexels();
    ASSERT_GE(texels.size(), 9U);
    EXPECT_EQ(texels[0], (std::array<float, 4>{2.0F, 2.0F, 8.0F, 8.0F}));
    EXPECT_FLOAT_EQ(texels[8][0], 1.0F);
}

// The records of a batch leave the hidden copies out, each with the custom data of its copy and the place of its attributes, and copies without attributes of their own share those of their instance.
TEST_F(Renderer3DTest, WritesTheListsOfTheCopiesIntoTheirRecords) {
    const Material3D material = Material3D::create();
    const MeshInstance3D painted = addAt({0.0F, -2.0F, 0.0F}, material);
    const MeshInstance3D crowd = addAt({0.0F, 0.0F, 0.0F}, material);
    const math::Mat4 place = placedAt({0.0F, 0.0F, 0.0F});
    world->setBatch(crowd, Copies3D{.transforms = {place, place, place, place}, .customData = {{1.0F, 0.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F, 0.0F}, {3.0F, 0.0F, 0.0F, 0.0F}, {4.0F, 0.0F, 0.0F, 0.0F}}, .attributes = std::vector<math::Vec4>(8, math::Vec4{1.0F, 1.0F, 1.0F, 1.0F}), .visible = {1, 0, 1, 1}});
    renderWorldEachFrame();
    getGpu().setRecordingWrites(true);
    fixture.frames(1);
    EXPECT_EQ(getRecordFloats(3, kCustomDataFloat), (std::vector<float>{1.0F, 3.0F, 4.0F}));
    EXPECT_EQ(getRecordFloats(3, kFirstAttributeFloat), (std::vector<float>{0.0F, 4.0F, 6.0F}));
    EXPECT_EQ(getRecordFloats(3, kAttributeCountFloat), (std::vector<float>{2.0F, 2.0F, 2.0F}));

    world->setBatch(crowd, Copies3D{.transforms = {place, place, place}, .visible = {0, 0, 0}});
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].draws, 1);

    world->setAttributes(painted, std::array{math::Vec4{1.0F, 0.0F, 0.0F, 0.0F}});
    world->setAttributes(crowd, std::array{math::Vec4{2.0F, 0.0F, 0.0F, 0.0F}, math::Vec4{3.0F, 0.0F, 0.0F, 0.0F}});
    world->setBatch(crowd, Copies3D{.transforms = {place, place, place}});
    fixture.frames(1);
    const std::vector<float> shared = getRecordFloats(3, kFirstAttributeFloat);
    ASSERT_EQ(shared.size(), 3U);
    EXPECT_EQ(shared[0], shared[1]);
    EXPECT_EQ(shared[1], shared[2]);
    EXPECT_EQ(getRecordFloats(3, kAttributeCountFloat), (std::vector<float>{2.0F, 2.0F, 2.0F}));
}

// A figure whose skin bends by dual quaternions takes the real and the dual part of the dual quaternion of each joint in its block, which its directory names as a negative texel, while the block of the frame before keeps the matrices it showed for the motion.
TEST_F(Renderer3DTest, WritesThePaletteOfAFigureThatBendsByDualQuaternions) {
    const Material3D material = Material3D::create();
    const MeshInstance3D figure = world->add({.mesh = makeDeformed(), .materials = {material}, .transform = placedAt({0.0F, 0.0F, 0.0F})});
    renderWorldEachFrame();
    getGpu().setRecordingWrites(true);
    fixture.frames(1);

    const math::Quat turn = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.5F);
    const std::array palette{math::Mat4::identity(), math::Mat4::compose({0.0F, 0.5F, 0.0F}, turn, {1.0F, 1.0F, 1.0F})};
    world->setPalette(figure, palette);
    world->setDualQuaternions(figure, true);
    fixture.frames(1);
    const std::vector<std::array<float, 4>> texels = getDeformTexels();
    ASSERT_GE(texels.size(), 16U);
    EXPECT_EQ(texels[0], (std::array<float, 4>{-9.0F, 2.0F, 15.0F, 8.0F}));
    EXPECT_EQ(texels[9], (std::array<float, 4>{0.0F, 0.0F, 0.0F, 1.0F}));
    EXPECT_EQ(texels[10], (std::array<float, 4>{0.0F, 0.0F, 0.0F, 0.0F}));
    EXPECT_EQ(texels[3], (std::array<float, 4>{0.0F, 1.0F, 0.0F, 0.0F}));

    const math::DualQuat expected = math::DualQuat::fromRotationTranslation(turn, {0.0F, 0.5F, 0.0F});
    const std::array<float, 8> bend{expected.real.x, expected.real.y, expected.real.z, expected.real.w, expected.dual.x, expected.dual.y, expected.dual.z, expected.dual.w};
    for (std::size_t index = 0; index < bend.size(); ++index) {
        EXPECT_NEAR(texels[12 + index / 4][index % 4], bend[index], 1e-5F);
    }
}

// The directories of the deformed instances move when one leaves the image, and an instance that stays where it was takes its new directory in its record, while the plain instance that moves into the place of the one that left names none.
TEST_F(Renderer3DTest, NamesTheMovedDirectoriesInTheRecordsOfTheDeformedInstances) {
    const Mesh3D deformed = makeDeformed();
    const Material3D material = Material3D::create();
    const MeshInstance3D first = world->add({.mesh = deformed, .materials = {material}, .transform = placedAt({-1.0F, 0.0F, 0.0F})});
    static_cast<void>(world->add({.mesh = deformed, .materials = {material}, .transform = placedAt({1.0F, 0.0F, 0.0F})}));
    static_cast<void>(addAt({0.0F, 1.0F, 0.0F}, material));
    renderWorldEachFrame();
    getGpu().setRecordingWrites(true);
    fixture.frames(1);
    EXPECT_EQ(getDirectories(3), (std::vector<float>{0.0F, 16.0F, 0.0F}));

    world->remove(first);
    fixture.frames(1);
    const std::vector<std::array<float, 4>> texels = getDeformTexels();
    ASSERT_FALSE(texels.empty());
    EXPECT_EQ(texels[0], (std::array<float, 4>{2.0F, 2.0F, 8.0F, 8.0F}));
    EXPECT_EQ(getDirectories(2), (std::vector<float>{0.0F, 0.0F}));
}

// An instance that deforms again takes new blocks, also in a frame where another one stops deforming, so its pose never comes from the blocks that an earlier layout gave it, which others hold now.
TEST_F(Renderer3DTest, GivesNewBlocksToAnInstanceThatDeformsAgain) {
    const Mesh3D deformed = makeDeformed();
    const Material3D material = Material3D::create();
    const MeshInstance3D first = world->add({.mesh = deformed, .materials = {material}, .transform = placedAt({-1.0F, 0.0F, 0.0F})});
    const MeshInstance3D second = world->add({.mesh = deformed, .materials = {material}, .transform = placedAt({1.0F, 0.0F, 0.0F})});
    renderWorldEachFrame();
    getGpu().setRecordingWrites(true);
    fixture.frames(1);
    world->setMesh(second, mesh);
    fixture.frames(1);

    world->setMesh(first, mesh);
    world->setMesh(second, deformed);
    fixture.frames(1);
    const std::vector<std::array<float, 4>> texels = getDeformTexels();
    ASSERT_GE(texels.size(), 17U);
    EXPECT_EQ(texels[0], (std::array<float, 4>{2.0F, 2.0F, 8.0F, 8.0F}));
    EXPECT_EQ(texels[16], (std::array<float, 4>{}));
}

// The copies of a batch of a skinned mesh take the palette and the weights of their instance, so their records name its directory, and a new palette leaves their records as they are.
TEST_F(Renderer3DTest, SharesThePaletteOfABatchedInstanceWithItsCopies) {
    const Material3D material = Material3D::create();
    static_cast<void>(world->add({.mesh = makeDeformed(), .materials = {material}, .transform = placedAt({0.0F, -2.0F, 0.0F})}));
    const MeshInstance3D crowd = world->add({.mesh = makeDeformed(), .materials = {material}});
    const std::array copies{placedAt({-1.0F, 0.0F, 0.0F}), placedAt({1.0F, 0.0F, 0.0F}), placedAt({0.0F, 1.0F, 0.0F})};
    world->setBatch(crowd, copies);
    renderWorldEachFrame();
    getGpu().setRecordingWrites(true);
    fixture.frames(1);
    EXPECT_EQ(getDirectories(3), (std::vector<float>{16.0F, 16.0F, 16.0F}));

    const std::array palette{math::Mat4::identity(), placedAt({0.0F, 0.5F, 0.0F})};
    world->setPalette(crowd, palette);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, static_cast<std::size_t>(Mesh3D::kDeformationWidth) * 16);
}

// A skinned and morphed mesh casts its shadow in its pose, through casters of its own whose vertex stage binds the deformation images and reads the directory of its record, as its surface does.
TEST_F(Renderer3DTest, CastsTheShadowsOfSkinnedAndMorphedMeshesInTheirPose) {
    static_cast<void>(world->add({.mesh = makeDeformed(), .materials = {Material3D::create()}}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 0.0F, 6.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 20.0F, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);
}

// The atlas keeps the tile of a light while the pose of a skinned and morphed caster in it holds, even when the app sets the same palette and weights again, and draws the tile again once the palette or the weights change.
TEST_F(Renderer3DTest, KeepsTheShadowOfADeformedCasterWhileItsPoseHolds) {
    const MeshInstance3D figure = world->add({.mesh = makeDeformed(), .materials = {Material3D::create()}});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 0.0F, 6.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 20.0F, .castsShadows = true}));
    renderWorldEachFrame();
    const std::array palette{math::Mat4::identity(), placedAt({0.0F, 0.5F, 0.0F})};
    world->setPalette(figure, palette);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);

    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);

    world->setPalette(figure, palette);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);

    const std::array bent{math::Mat4::identity(), placedAt({0.0F, 0.75F, 0.0F})};
    world->setPalette(figure, bent);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);

    const std::array weights{1.0F};
    world->setMorphWeights(figure, weights);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);

    world->setMorphWeights(figure, weights);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 0U);
    EXPECT_EQ(getRenderer().getStats().shadowTilesCached, 1U);
}

// On a device that runs compute programs, a skinned and morphed caster bends once in a frame where its pose changed, before the shadow maps read its bent positions, while a frame that keeps its pose and a figure that casts no shadow bend nothing.
TEST_F(Renderer3DTest, BendsADeformedCasterOnceForEveryPose) {
    const MeshInstance3D figure = world->add({.mesh = makeDeformed(), .materials = {Material3D::create()}});
    const MeshInstance3D shadowless = world->add({.mesh = makeDeformed(), .materials = {Material3D::create()}, .transform = placedAt({2.0F, 0.0F, 0.0F}), .castsShadows = false});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 0.0F, 6.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 20.0F, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(3);
    const int still = getGpu().getLastFrame().dispatches;

    const std::array palette{math::Mat4::identity(), placedAt({0.0F, 0.5F, 0.0F})};
    world->setPalette(figure, palette);
    world->setPalette(shadowless, palette);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(getGpu().getLastFrame().dispatches, still + 1);
    EXPECT_EQ(getRenderer().getStats().shadowTiles, 1U);

    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().dispatches, still);
}

// Once its storage has grown, a frame that poses and morphs every deformed instance of a world allocates no more than an empty frame.
TEST_F(Renderer3DTest, DeformsAFrameThatRepeatsWithoutAllocating) {
    const Mesh3D deformed = makeDeformed();
    const Material3D material = Material3D::create();
    std::vector<MeshInstance3D> figures;
    for (int index = 0; index < 20; ++index) {
        figures.push_back(world->add({.mesh = deformed, .materials = {material}, .transform = placedAt({static_cast<float>(index % 5) * 0.4F - 1.0F, static_cast<float>(index / 5) * 0.4F - 0.8F, 0.0F})}));
    }

    static_cast<void>(world->addLight({.direction = {1.0F, -1.0F, -1.0F}, .castsShadows = true}));
    camera.antialiasing = "temporal";
    std::size_t frame = 0;
    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine&) {
        const float angle = static_cast<float>(frame) * 0.1F;
        const std::array palette{math::Mat4::identity(), placedAt({std::sin(angle) * 0.2F, 0.0F, 0.0F})};
        const std::array weights{std::cos(angle)};
        for (const MeshInstance3D figure : figures) {
            world->setPalette(figure, palette);
            world->setMorphWeights(figure, weights);
        }

        ++frame;
        getRenderer().render(world, camera);
    });
    // clang-format on
    EXPECT_EQ(drawn, empty);
}

// A device without indirect draws draws every copy of a large batch.
TEST(Renderer3DDeviceTest, DrawsEveryCopyWithoutTheProgramsThatCullThem) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.indirectBuffers = false;
        capabilities.multiDrawIndirect = false;
        capabilities.indirectDrawCount = false;
        capabilities.indirectFirstInstance = false;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    MeshData3D data;
    data.positions = {{0.0F, 0.0F, 0.0F}, {0.2F, 0.0F, 0.0F}, {0.0F, 0.2F, 0.0F}};
    data.indices = {0, 1, 2};
    const auto world = std::make_shared<RenderWorld3D>();
    const MeshInstance3D batched = world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data), .materials = {Material3D::create()}});
    const std::vector<math::Mat4> copies(600, math::Mat4::identity());
    world->setBatch(batched, copies);

    Camera3D camera;
    camera.position = {0.0F, 0.0F, 4.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    // clang-format on
    fixture.frames(1);
    const auto& device = dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
    const gpu::NullDevice::PassRecord& pass = device.getLastFrame().passes[0];
    EXPECT_EQ(pass.draws, 1);
    EXPECT_EQ(pass.indirectDraws, 0);
    EXPECT_EQ(fixture.engine().getService<Renderer3D>().getStats().testedCopies, 0U);
}

// A device whose indirect draws start at no other instance than the first draws each mesh of a pool alone from the buffers they share.
TEST(Renderer3DDeviceTest, DrawsTheMeshesOfAPoolOneByOneWithoutIndirectDraws) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.indirectFirstInstance = false;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    const MeshPool3D pool = MeshPool3D::create(fixture.engine().getGraphics(), {.attributes = {MeshData3D::Semantic::Position}});
    const Material3D material = Material3D::create();
    const auto world = std::make_shared<RenderWorld3D>();
    for (int index = 0; index < 5; ++index) {
        MeshData3D data;
        data.positions = {{0.0F, 0.0F, 0.0F}, {0.2F, 0.0F, 0.0F}, {0.0F, 0.2F, 0.0F}};
        data.indices = {0, 1, 2};
        const math::Vec3 place{static_cast<float>(index) * 0.2F - 0.5F, 0.0F, 0.0F};
        static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), data, {.pool = &pool}), .materials = {material}, .transform = math::Mat4::compose(place, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    Camera3D camera;
    camera.position = {0.0F, 0.0F, 4.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    // clang-format on
    fixture.frames(1);
    const auto& device = dynamic_cast<const gpu::NullDevice&>(fixture.engine().getGraphics().getGpu());
    const gpu::NullDevice::PassRecord& pass = device.getLastFrame().passes[0];
    EXPECT_EQ(pass.draws, 5);
    EXPECT_EQ(pass.indirectDraws, 0);
}

} // namespace haylen::graphics3d
