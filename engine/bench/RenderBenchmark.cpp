#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/2d/animation/AtlasBuilder.hpp"
#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Glass.hpp"
#include "haylen/2d/graphics/Path.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/2d/graphics/Sprite.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/animation/Skinning3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/WaterExclusions3D.hpp"
#include "haylen/3d/graphics/WaterWaves3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/KeyframeEffect.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/Ui.hpp"
#include "platform/SdkShaders.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkTable.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkShaders.hpp"

namespace haylen::bench {

// Times whole engine frames that draw sprites, shapes, paths, text, rich text and a screen of interface components on the headless platform, through its null device or offscreen through the device that `--graphics-api` names, and prints for each scene the CPU time of a frame and the time of the GPU where the device measures it, with the draw calls, instances and uploaded bytes the renderer reports, and the allocations of the frame thread.
class RenderBenchmark final {
  public:
    static int run(BenchmarkGpu& gpu) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-render-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Render Benchmark", "identifier": "com.haylen.app.renderbenchmark", "design": {"width": 1920, "height": 1080}})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        // The benchmark plays its package as the players of an SDK do, with the shader packages of 3D of the build, since rows of 3D without them would time frames that draw nothing.
        const std::optional<std::filesystem::path> shaders = BenchmarkShaders::find();
        if (!shaders) {
            std::fprintf(stderr, "The render benchmark found no shader packages of 3D of the build. Run it with \"haylen engine bench\", which builds them with it.\n");
            return 1;
        }

        const std::shared_ptr<io::Package> package = platform::SdkShaders::mount(std::make_shared<io::MemoryPackage>("render-benchmark", std::move(files)), shaders);
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });

        gpu.printDevice(engine);
        BenchmarkTable::printTitles("Scene", kTableColumns);
        measureSprites(engine, gpu);
        measureOverdraw(engine, gpu);
        measureShapes(engine, gpu);
        measureGlass(engine, gpu);
        measurePaths(engine, gpu);
        measureText(engine, gpu);
        measureRichText(engine, gpu);
        measureInterface(engine, gpu);
        readShaders3D(engine);
        measureViews3D(engine, gpu);
        measureSpots3D(engine, gpu);
        measureWater3D(engine, gpu);
        measureCrowd3D(engine, gpu);
        measureBatches3D(engine, gpu);
        measureSkinning3D(engine, gpu);
        measureBodies3D(engine, gpu);
        measurePacking();
        const bool failed = engine.getError() != nullptr;
        engine.stop();
        return failed ? 1 : 0;
    }

    // Counts the allocations of the frame thread while a measurement runs.
    class Allocations final {
      public:
        static void record(std::size_t size) noexcept {
            if (counting) {
                ++count;
                total += size;
            }
        }

        static thread_local bool counting;
        static thread_local std::uint64_t count;
        static thread_local std::uint64_t total;
    };

  private:
    using Draw = std::function<void(core::Engine&)>;

    // An effect of the screen that draws nothing and declares the channels of the occlusion image it writes, so two views of the same G-buffer differ only in the program of their lit surfaces: the plain one, or the one that reads the light of the screen.
    class ScreenLightProbe final : public graphics3d::ViewEffect3D {
      public:
        explicit ScreenLightProbe(gpu::Device::ColorMask channels) : written(channels) {}

        [[nodiscard]] Support getSupport(graphics3d::Tier3D, const gpu::Device::Capabilities&) const override {
            return {};
        }
        [[nodiscard]] Needs getNeeds(graphics3d::Tier3D, const gpu::Device::Capabilities&) const override {
            return {};
        }
        [[nodiscard]] Outputs getOutputs(graphics3d::Tier3D, const gpu::Device::Capabilities&) const override {
            return {.occlusion = written};
        }
        bool render(const Surfaces&) override {
            return false;
        }
        [[nodiscard]] std::vector<std::string> getTileChanges(int) const override {
            return {};
        }

      private:
        gpu::Device::ColorMask written;
    };

    // Runs the drawing of a measurement inside a real frame.
    class DrawingScene final : public core::Scene {
      public:
        explicit DrawingScene(Draw function) : draw(std::move(function)) {}

        void render(core::Engine& engine) override {
            draw(engine);
        }

      private:
        Draw draw;
    };

    static constexpr int kWarmupFrames = 30;
    static constexpr int kFrames = 300;
    static constexpr std::array<std::string_view, 6> kTableColumns{"GPU ms", "Draws", "Instances", "Upload KB", "Allocs", "Alloc KB"};
    static constexpr double kFrameSeconds = 1.0 / 60.0;

    // The packings that warm the packing up before the ones that the row times.
    static constexpr int kPackingWarmups = 5;
    static constexpr int kPackingRuns = 30;

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    static void measure(core::Engine& engine, BenchmarkGpu& gpu, std::string_view name, Draw draw) {
        engine.getService<core::SceneManager>().replace(std::make_shared<DrawingScene>(std::move(draw)));

        for (int frame = 0; frame < kWarmupFrames; ++frame) {
            engine.frame(kFrameSeconds);
        }

        // The counters of the frame composer add up every renderer, so the rows of 2D and 3D read the same columns.
        std::uint64_t uploaded = 0;
        debug::Counters counters;
        Allocations::count = 0;
        Allocations::total = 0;
        gpu.resetFrames();

        for (int frame = 0; frame < kFrames; ++frame) {
            const auto started = std::chrono::steady_clock::now();
            Allocations::counting = true;
            engine.frame(kFrameSeconds);
            Allocations::counting = false;
            gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
            counters.clear();
            engine.getFrameComposer().reportStats(counters);
            uploaded += counters.get("uploadedBytes");
        }

        // A frame of an app that stopped draws nothing, so its row would time an empty frame.
        if (engine.getError() != nullptr) {
            BenchmarkTable::printValue(name, "Failed, the app stopped with the error above.");
            return;
        }

        const std::size_t drawCalls = counters.get("drawCalls");
        const std::size_t instances = counters.get("instances") + counters.get("instances3D");
        const std::array<BenchmarkTable::Column, 6> columns{{
            gpu.getGpuColumn(),
            {kTableColumns[1], std::to_string(drawCalls)},
            {kTableColumns[2], std::to_string(instances)},
            {kTableColumns[3], std::format("{:.1f}", static_cast<double>(uploaded) / kFrames / 1024.0)},
            {kTableColumns[4], std::format("{:.1f}", static_cast<double>(Allocations::count) / kFrames)},
            {kTableColumns[5], std::format("{:.2f}", static_cast<double>(Allocations::total) / kFrames / 1024.0)},
        }};
        BenchmarkTable::addRow(name, gpu.getFrameTimes(), columns);
    }

    // The views of 3D draw once the shader packages of 3D read on the I/O pool, so the benchmark reads them before it measures a view.
    static void readShaders3D(core::Engine& engine) {
        const graphics3d::Shaders3D& shaders = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getShaders();
        shaders.preload();
        while (!shaders.isLoaded()) {
            engine.frame(kFrameSeconds);
        }
    }

    // A 3D view of the whole screen: a floor and 768 lit boxes under a sun with four cascades of shadows and a hemisphere light, with one sample in each pixel and with the default count of the device, so the difference is what the samples of the view cost, then with the ambient occlusion of the view, which adds the G-buffer and its two passes, then with an outline around every surface, which adds the G-buffer, the mask, the search and the edge over the whole screen, and then in the row `lights-1000` with 1000 lamps over the boxes, all of which the view takes and its clusters hand to the surfaces they reach.
    static void measureViews3D(core::Engine& engine, BenchmarkGpu& gpu) {
        graphics3d::MeshData3D data;
        const std::array<math::Vec3, 6> normals{{{1.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}}};
        for (const math::Vec3 normal : normals) {
            const math::Vec3 side = std::abs(normal.y) > 0.5F ? math::Vec3{1.0F, 0.0F, 0.0F} : math::Vec3{0.0F, 1.0F, 0.0F};
            const math::Vec3 across = math::Vec3::cross(normal, side);
            const auto base = static_cast<std::uint32_t>(data.positions.size());
            for (const std::array<float, 2> corner : {std::array{-0.5F, -0.5F}, std::array{0.5F, -0.5F}, std::array{0.5F, 0.5F}, std::array{-0.5F, 0.5F}}) {
                data.positions.push_back(normal * 0.5F + side * corner[0] + across * corner[1]);
                data.normals.push_back(normal);
            }

            data.indices.insert(data.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
        }

        graphics3d::MeshData3D floorData;
        floorData.positions = {{-60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, -60.0F}, {-60.0F, 0.0F, -60.0F}};
        floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
        floorData.indices = {0, 1, 2, 0, 2, 3};
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(engine.getGraphics(), data);
        const graphics3d::Material3D clay = graphics3d::Material3D::create({.baseColor = {0.8F, 0.55F, 0.35F, 1.0F}, .roughness = 0.6F});
        std::vector<graphics3d::MeshInstance3D> instances;
        instances.push_back(world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), floorData), .materials = {graphics3d::Material3D::create({.roughness = 0.9F})}}));
        for (int index = 0; index < 768; ++index) {
            const math::Vec3 place{static_cast<float>(index % 32) * 1.6F - 25.0F, 0.5F + static_cast<float>(index % 3) * 0.4F, -static_cast<float>(index / 32) * 1.6F};
            instances.push_back(world->add({.mesh = box, .materials = {clay}, .transform = math::Mat4::compose(place, math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(index) * 0.37F), {1.0F, 1.0F, 1.0F})}));
        }

        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}, .castsShadows = true}));
        static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 6.0F, 8.0F};
        camera.lookAt({0.0F, 0.0F, -12.0F});

        const int samples = engine.getService<haylen::graphics3d::Renderer3D>().getDefaultSamples();
        for (const int count : {1, samples}) {
            camera.samples = count;
            const std::string name = count == 1 ? std::string("3D view, 768 lit boxes with shadows, 1 sample") : std::format("3D view, 768 lit boxes with shadows, {} samples", count);
            // clang-format off
            measure(engine, gpu, name, [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }

        graphics3d::Camera3D occluded = camera;
        occluded.samples = samples;
        occluded.effects = {"ambientOcclusion"};
        // clang-format off
        measure(engine, gpu, std::format("3D view, 768 lit boxes with occlusion, {} samples", samples), [world, occluded](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, occluded);
        });
        // clang-format on

        // Every surface of the view draws an outline of 3 points, so the mask, the search and the edge cover the whole screen.
        for (const graphics3d::MeshInstance3D instance : instances) {
            world->setOutline(instance, graphics3d::RenderWorld3D::Outline{.color = {1.0F, 0.8F, 0.2F, 1.0F}, .width = 3.0F});
        }

        camera.samples = samples;
        // clang-format off
        measure(engine, gpu, std::format("3D view, 768 lit boxes with outlines, {} samples", samples), [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on

        for (const graphics3d::MeshInstance3D instance : instances) {
            world->setOutline(instance, std::nullopt);
        }

        measureScreenLight(engine, gpu);

        for (int index = 0; index < 1000; ++index) {
            const math::Vec3 place{static_cast<float>(index % 40) * 1.3F - 26.0F, 1.6F, -static_cast<float>(index / 40) * 1.3F + 4.0F};
            const math::Color color{0.5F + 0.5F * static_cast<float>(index % 3) / 2.0F, 0.7F, 1.0F - 0.5F * static_cast<float>(index % 5) / 4.0F, 1.0F};
            static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Point, .color = color, .intensity = 2.0F, .position = place, .range = 3.0F}));
        }

        camera.samples = samples;
        // clang-format off
        measure(engine, gpu, std::format("lights-1000, 768 lit boxes, {} samples", samples), [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on

        // The camera turns a little in every frame, so the view lists the lights of its clusters again in every frame, through compute programs on a device with compute and on the CPU elsewhere.
        const auto turn = std::make_shared<float>(0.0F);
        // clang-format off
        measure(engine, gpu, std::format("lights-1000 turning, 768 lit boxes, {} samples", samples), [world, camera, turn](core::Engine& current) {
            *turn += 0.002F;
            graphics3d::Camera3D turned = camera;
            turned.lookAt({std::sin(*turn) * 4.0F, 0.0F, -12.0F});
            current.getService<haylen::graphics3d::Renderer3D>().render(world, turned);
        });
        // clang-format on
    }

    // A hundred spot lights that cast shadows, each over a box on a floor, with the tiles of the atlas that the cache keeps while nothing moves, then with one box that moves in every frame, which draws the tile of its spot alone, then with every spot moving, which draws every tile in every frame, and then still again with the soft shadows of the percentage-closer and variance filters.
    static void measureSpots3D(core::Engine& engine, BenchmarkGpu& gpu) {
        graphics3d::MeshData3D floorData;
        floorData.positions = {{-40.0F, 0.0F, 40.0F}, {40.0F, 0.0F, 40.0F}, {40.0F, 0.0F, -40.0F}, {-40.0F, 0.0F, -40.0F}};
        floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
        floorData.indices = {0, 1, 2, 0, 2, 3};
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::box({.size = {0.6F, 0.6F, 0.6F}}));
        const graphics3d::Material3D clay = graphics3d::Material3D::create({.baseColor = {0.8F, 0.55F, 0.35F, 1.0F}, .roughness = 0.6F});
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), floorData), .materials = {graphics3d::Material3D::create({.roughness = 0.9F})}}));
        std::vector<graphics3d::MeshInstance3D> boxes;
        std::vector<graphics3d::LightInstance3D> spots;
        for (int index = 0; index < 100; ++index) {
            const math::Vec3 place{static_cast<float>(index % 10) * 2.5F - 11.25F, 0.0F, -static_cast<float>(index / 10) * 2.5F};
            boxes.push_back(world->add({.mesh = box, .materials = {clay}, .transform = math::Mat4::compose(place + math::Vec3{0.3F, 0.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
            spots.push_back(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Spot, .intensity = 30.0F, .position = place + math::Vec3{0.0F, 3.0F, 0.0F}, .range = 4.0F, .outerConeAngle = 0.7F, .castsShadows = true}));
        }

        graphics3d::Camera3D camera;
        camera.position = {0.0F, 12.0F, 8.0F};
        camera.lookAt({0.0F, 0.0F, -12.0F});
        // clang-format off
        measure(engine, gpu, "3D view, 100 spots with shadows, still", [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on

        auto frame = std::make_shared<int>(0);
        // clang-format off
        measure(engine, gpu, "3D view, 100 spots with shadows, 1 box moving", [world, camera, boxes, frame](core::Engine& current) {
            const float lift = 0.5F + 0.2F * static_cast<float>(++*frame % 2);
            world->setTransform(boxes[0], math::Mat4::compose({-10.95F, lift, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        measure(engine, gpu, "3D view, 100 spots with shadows, all moving", [world, camera, spots, frame](core::Engine& current) {
            const float sway = ++*frame % 2 == 0 ? 0.05F : -0.05F;
            for (const graphics3d::LightInstance3D spot : spots) {
                graphics3d::RenderWorld3D::LightOptions light = world->getLight(spot);
                light.position.x += sway;
                world->setLight(spot, light);
            }

            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on

        for (const graphics3d::RenderWorld3D::ShadowFilter filter : {graphics3d::RenderWorld3D::ShadowFilter::Pcss, graphics3d::RenderWorld3D::ShadowFilter::Vsm}) {
            for (const graphics3d::LightInstance3D spot : spots) {
                graphics3d::RenderWorld3D::LightOptions light = world->getLight(spot);
                light.shadowFilter = filter;
                world->setLight(spot, light);
            }

            // clang-format off
            measure(engine, gpu, std::format("3D view, 100 spots with {} shadows, still", core::EnumNames<graphics3d::RenderWorld3D::ShadowFilter>::name(filter)), [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }
    }

    // The baseline of a large 3D world: ten thousand instances of a hundred kinds of rocks with three levels of detail each, spread over a field four hundred meters deep under a sun without shadows, seen by a camera that sees about a third of them, then with a draw distance of 80 meters on each rock, so the difference is what the culling by distance saves, and then with a bias of 0.5 on the levels of detail, which turns the far rocks coarse sooner.
    static void measureCrowd3D(core::Engine& engine, BenchmarkGpu& gpu) {
        std::vector<graphics3d::Mesh3D> rocks;
        for (int kind = 0; kind < 100; ++kind) {
            const graphics3d::MeshData3D sphere = graphics3d::Primitives3D::sphere({.radius = 0.4F + static_cast<float>(kind % 7) * 0.1F, .widthSegments = 24 + kind % 4 * 4, .heightSegments = 12 + kind % 3 * 2, .tangents = false});
            rocks.push_back(graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::MeshTools3D::generateLods(sphere, {.levels = 2, .ratio = 0.3F, .maxError = 1.0F, .screenSize = 0.2F})));
        }

        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const std::array<graphics3d::Material3D, 3> materials{graphics3d::Material3D::create({.baseColor = {0.5F, 0.5F, 0.45F, 1.0F}, .roughness = 0.8F}), graphics3d::Material3D::create({.baseColor = {0.6F, 0.5F, 0.4F, 1.0F}, .roughness = 0.8F}), graphics3d::Material3D::create({.baseColor = {0.4F, 0.45F, 0.5F, 1.0F}, .roughness = 0.8F})};
        std::vector<graphics3d::MeshInstance3D> instances;
        for (int index = 0; index < 10000; ++index) {
            const math::Vec3 place{static_cast<float>(index % 100) * 4.0F - 200.0F, 0.5F, -static_cast<float>(index / 100) * 4.0F};
            const std::vector<graphics3d::Material3D> slots{materials[static_cast<std::size_t>(index % 3)]};
            instances.push_back(world->add({.mesh = rocks[static_cast<std::size_t>(index % 100)], .materials = slots, .transform = math::Mat4::compose(place, math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(index) * 0.61F), {1.0F, 1.0F, 1.0F})}));
        }

        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}}));
        static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 4.0F, 6.0F};
        camera.lookAt({0.0F, 0.0F, -40.0F});
        camera.samples = 1;
        camera.farPlane = 500.0F;
        // clang-format off
        const auto draw = [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        };
        // clang-format on
        measure(engine, gpu, "3D view, 10000 rocks of 100 kinds", draw);

        for (const graphics3d::MeshInstance3D instance : instances) {
            world->setDrawDistance(instance, 0.0F, 80.0F);
        }

        measure(engine, gpu, "3D view, 10000 rocks within 80 meters", draw);

        for (const graphics3d::MeshInstance3D instance : instances) {
            world->setLodBias(instance, 0.5F);
        }

        measure(engine, gpu, "3D view, 10000 rocks, bias of detail 0.5", draw);
    }

    // A 3D view of a sea of waves that covers the screen over a bank of sand that runs from the shore down to 6 meters under it, with the default samples of the device, once with a hard edge where the water meets the sand, once with a soft edge that fades the water over its first meter of depth, so the difference is what the fade costs, and once with 8 boxes that keep the water out on top of the soft edge, so the difference from the row before is what the boxes cost.
    static void measureWater3D(core::Engine& engine, BenchmarkGpu& gpu) {
        constexpr int kWaterSegments = 128;
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        graphics3d::MeshData3D bankData;
        bankData.positions = {{-60.0F, 1.0F, 20.0F}, {60.0F, 1.0F, 20.0F}, {60.0F, -6.0F, -80.0F}, {-60.0F, -6.0F, -80.0F}};
        bankData.normals.assign(4, math::Vec3{0.0F, 100.0F, 7.0F}.getNormalized());
        bankData.indices = {0, 1, 2, 0, 2, 3};
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), bankData), .materials = {graphics3d::Material3D::create({.baseColor = {0.8F, 0.7F, 0.5F, 1.0F}, .roughness = 0.9F})}}));

        graphics3d::Material3D::Options options{.alphaMode = graphics3d::Material3D::AlphaMode::Blend};
        options.shader = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("water");
        graphics3d::Material3D sea = graphics3d::Material3D::create(options);
        const std::array color{0.02F, 0.17F, 0.19F, 0.85F};
        const std::array foam{0.92F, 0.96F, 1.0F, 0.3F};
        const std::array waterSurface{0.05F, 0.25F, 1.1F, 0.4F};
        sea.set("water_color", color);
        sea.set("water_foam", foam);
        sea.set("water_surface", waterSurface);
        const math::GerstnerWaves3D waves({{.direction = {1.0F, 0.0F}, .wavelength = 8.0F, .amplitude = 0.1F, .steepness = 0.3F}, {.direction = {-1.0F, 0.3F}, .wavelength = 2.5F, .amplitude = 0.027F}});
        graphics3d::WaterWaves3D::write(sea, waves, 1.0F);
        const graphics3d::MeshData3D waterData = graphics3d::Primitives3D::plane({.size = {120.0F, 100.0F}, .widthSegments = kWaterSegments, .depthSegments = kWaterSegments, .tangents = false});
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), waterData), .materials = {sea}, .transform = math::Mat4::compose({0.0F, 0.0F, -30.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .castsShadows = false}));

        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}, .castsShadows = true}));
        static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 5.0F, 10.0F};
        camera.lookAt({0.0F, 0.0F, -10.0F});
        camera.samples = engine.getService<haylen::graphics3d::Renderer3D>().getDefaultSamples();
        // clang-format off
        const auto draw = [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        };
        // clang-format on
        measure(engine, gpu, "3D water over a bank, hard edge", draw);

        options.softDistance = 1.0F;
        sea.setOptions(options);
        measure(engine, gpu, "3D water over a bank, soft edge", draw);

        std::vector<math::Obb3D> boxes;
        for (std::size_t index = 0; index < graphics3d::WaterExclusions3D::kMaxBoxes; ++index) {
            const math::Vec3 center{static_cast<float>(index % 4) * 6.0F - 9.0F, 0.0F, -static_cast<float>(index / 4) * 8.0F - 4.0F};
            boxes.push_back({.center = center, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(index) * 0.4F), .halfExtents = {1.5F, 0.5F, 0.8F}});
        }

        graphics3d::WaterExclusions3D::write(sea, boxes);
        measure(engine, gpu, "3D water over a bank, soft edge, 8 dry boxes", draw);
    }

    // A 3D view of 100 thousand lit boxes on a grid of 200 by 500 meters as the copies of two batches of 50 thousand, which draw in one call each in every pass, once with copies that stay and once with copies that all move each frame, so the difference is what writing and uploading the matrices of every copy costs.
    static void measureBatches3D(core::Engine& engine, BenchmarkGpu& gpu) {
        constexpr int kColumns = 200;
        constexpr int kCopies = 50000;
        graphics3d::MeshData3D data;
        data.positions = {{-0.5F, -0.5F, -0.5F}, {0.5F, -0.5F, -0.5F}, {0.5F, 0.5F, -0.5F}, {-0.5F, 0.5F, -0.5F}, {-0.5F, -0.5F, 0.5F}, {0.5F, -0.5F, 0.5F}, {0.5F, 0.5F, 0.5F}, {-0.5F, 0.5F, 0.5F}};
        data.indices = {4, 5, 6, 4, 6, 7, 1, 0, 3, 1, 3, 2, 5, 1, 2, 5, 2, 6, 0, 4, 7, 0, 7, 3, 7, 6, 2, 7, 2, 3, 0, 1, 5, 0, 5, 4};
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(engine.getGraphics(), data);
        const graphics3d::Material3D clay = graphics3d::Material3D::create({.baseColor = {0.8F, 0.55F, 0.35F, 1.0F}, .roughness = 0.6F});
        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}}));
        static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));

        // The matrices of the copies of each batch by columns, 16 floats each, whose translation starts at the thirteenth float.
        auto batches = std::make_shared<std::vector<std::pair<graphics3d::MeshInstance3D, std::vector<float>>>>();
        for (int batch = 0; batch < 2; ++batch) {
            std::vector<float> copies(static_cast<std::size_t>(kCopies) * 16);
            for (int index = 0; index < kCopies; ++index) {
                const int cell = batch * kCopies + index;
                const math::Vec3 place{static_cast<float>(cell % kColumns) - kColumns / 2.0F, 0.5F, -static_cast<float>(cell / kColumns)};
                const math::Mat4 copy = math::Mat4::compose(place, math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(cell) * 0.37F), {0.6F, 0.6F, 0.6F});
                for (std::size_t column = 0; column < 4; ++column) {
                    const math::Vec4 values = copy.getColumn(column);
                    const std::size_t first = static_cast<std::size_t>(index) * 16 + column * 4;
                    copies[first] = values.x;
                    copies[first + 1] = values.y;
                    copies[first + 2] = values.z;
                    copies[first + 3] = values.w;
                }
            }

            const graphics3d::MeshInstance3D boxes = world->add({.mesh = box, .materials = {clay}});
            world->setBatch(boxes, std::span<const float>(copies));
            batches->emplace_back(boxes, std::move(copies));
        }

        graphics3d::Camera3D camera;
        camera.position = {0.0F, 40.0F, 30.0F};
        camera.lookAt({0.0F, 0.0F, -120.0F});
        camera.samples = 1;
        // clang-format off
        measure(engine, gpu, "3D view, batches of 100000 boxes", [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        measure(engine, gpu, "3D view, batches of 100000 moving boxes", [world, camera, batches](core::Engine& current) {
            const auto frame = static_cast<float>(current.getClock().getFrameIndex());
            for (auto& [boxes, copies] : *batches) {
                for (std::size_t first = 0; first < copies.size(); first += 16) {
                    copies[first + 13] = 0.5F + 0.25F * std::sin(copies[first + 12] * 0.1F + frame * 0.05F);
                }

                world->setBatch(boxes, std::span<const float>(copies));
            }

            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on
    }

    // 500 characters of a mesh of 64 joints, each in a pose of its own in every frame, bent on the CPU by linear blend skinning into a dynamic mesh of each character that the frame sends again, and then bent on the GPU by the palette of each instance of one skinned mesh, so the difference is what the skinning of the GPU saves the frame thread and the uploads.
    static void measureSkinning3D(core::Engine& engine, BenchmarkGpu& gpu) {
        constexpr std::size_t kJoints = 64;
        constexpr std::size_t kSegments = 16;
        constexpr std::size_t kCharacters = 500;

        // A column of a ring for each joint and one more at its top, each ring following its joint and a share of the joint above it.
        graphics3d::MeshData3D skinned;
        std::vector<std::uint16_t> joints;
        std::vector<float> weights;
        for (std::size_t ring = 0; ring <= kJoints; ++ring) {
            const auto lower = static_cast<std::uint16_t>(std::min(ring, kJoints - 1));
            const auto upper = static_cast<std::uint16_t>(std::min(ring + 1, kJoints - 1));
            const float share = lower == upper ? 0.0F : 0.3F;
            for (std::size_t segment = 0; segment <= kSegments; ++segment) {
                const float angle = math::Math::kTau * static_cast<float>(segment) / static_cast<float>(kSegments);
                const math::Vec3 normal{std::sin(angle), 0.0F, std::cos(angle)};
                skinned.positions.push_back({normal.x * 0.12F, static_cast<float>(ring) * 0.028F, normal.z * 0.12F});
                skinned.normals.push_back(normal);
                skinned.joints.push_back({lower, upper, 0, 0});
                skinned.weights.push_back({1.0F - share, share, 0.0F, 0.0F});
                joints.insert(joints.end(), {lower, upper, 0, 0});
                weights.insert(weights.end(), {1.0F - share, share, 0.0F, 0.0F});
            }
        }

        for (std::size_t ring = 0; ring < kJoints; ++ring) {
            for (std::size_t segment = 0; segment < kSegments; ++segment) {
                const auto bottom = static_cast<std::uint32_t>(ring * (kSegments + 1) + segment);
                const auto top = static_cast<std::uint32_t>(bottom + kSegments + 1);
                skinned.indices.insert(skinned.indices.end(), {bottom, bottom + 1, top + 1, bottom, top + 1, top});
            }
        }

        graphics3d::MeshData3D rest = skinned;
        rest.joints.clear();
        rest.weights.clear();
        const animation3d::SkinWeights3D skin(4, std::move(joints), std::move(weights), kJoints);
        const graphics3d::Material3D clay = graphics3d::Material3D::create({.baseColor = {0.8F, 0.55F, 0.35F, 1.0F}, .roughness = 0.6F});
        const auto cpuWorld = std::make_shared<graphics3d::RenderWorld3D>();
        const auto gpuWorld = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Mesh3D shared = graphics3d::Mesh3D::create(engine.getGraphics(), skinned);
        std::vector<graphics3d::Mesh3D> bodies;
        std::vector<graphics3d::MeshInstance3D> figures;
        for (std::size_t index = 0; index < kCharacters; ++index) {
            const math::Mat4 place = math::Mat4::compose({static_cast<float>(index % 25) * 0.8F - 10.0F, 0.0F, -static_cast<float>(index / 25) * 0.8F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
            bodies.push_back(graphics3d::Mesh3D::create(engine.getGraphics(), rest, {.dynamic = true}));
            static_cast<void>(cpuWorld->add({.mesh = bodies.back(), .materials = {clay}, .transform = place}));
            figures.push_back(gpuWorld->add({.mesh = shared, .materials = {clay}, .transform = place}));
        }

        for (const auto& world : {cpuWorld, gpuWorld}) {
            static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}}));
            static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
        }

        graphics3d::Camera3D camera;
        camera.position = {0.0F, 4.0F, 6.0F};
        camera.lookAt({0.0F, 0.0F, -8.0F});
        camera.samples = 1;
        // clang-format off
        measure(engine, gpu, "3D view, 500 characters of 64 joints on CPU", [cpuWorld, camera, rest, skin, bodies, palette = std::vector<math::Mat4>(kJoints), posed = rest, frame = 0](core::Engine& current) mutable {
            for (std::size_t index = 0; index < bodies.size(); ++index) {
                posePalette(palette, static_cast<float>(frame) * 0.05F + static_cast<float>(index) * 0.1F);
                animation3d::Skinning3D::applyLinear(skin, palette, {.positions = rest.positions, .normals = rest.normals, .skinnedPositions = posed.positions, .skinnedNormals = posed.normals});
                bodies[index].updateVertices(current.getGraphics(), posed, 0);
            }

            ++frame;
            current.getService<haylen::graphics3d::Renderer3D>().render(cpuWorld, camera);
        });
        measure(engine, gpu, "3D view, 500 characters of 64 joints on GPU", [gpuWorld, camera, figures, palette = std::vector<math::Mat4>(kJoints), frame = 0](core::Engine& current) mutable {
            for (std::size_t index = 0; index < figures.size(); ++index) {
                posePalette(palette, static_cast<float>(frame) * 0.05F + static_cast<float>(index) * 0.1F);
                gpuWorld->setPalette(figures[index], palette);
            }

            ++frame;
            current.getService<haylen::graphics3d::Renderer3D>().render(gpuWorld, camera);
        });
        // clang-format on
    }

    // A sway that grows up the joints of a column, which leans each joint by the square of its height along the phase.
    static void posePalette(std::span<math::Mat4> palette, float phase) {
        const float lean = std::sin(phase) * 0.0004F;
        for (std::size_t joint = 0; joint < palette.size(); ++joint) {
            const auto height = static_cast<float>(joint);
            palette[joint] = math::Mat4::compose({lean * height * height, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
        }
    }

    // The time that placing the instances takes inside the frames of a measurement, which the row of the instances prints under the row of its frame.
    struct HandOver {
        double milliseconds = 0.0;
        int calls = 0;
    };

    // A bin of 4000 toys of three meshes, each with a tint of its own, under a sun with four cascades of shadows, placed in every frame from the 7 floats of each that 3D physics hands over, once with every toy at rest and once with every toy moving, so the first row shows what toys at rest cost and the second what placing and uploading every toy costs, with the time of the hand-over in C++.
    static void measureBodies3D(core::Engine& engine, BenchmarkGpu& gpu) {
        constexpr int kToys = 4000;
        constexpr int kSide = 20;
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const std::array<graphics3d::Mesh3D, 3> meshes{graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::box({.size = {0.4F, 0.4F, 0.4F}, .tangents = false})), graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::sphere({.radius = 0.2F, .widthSegments = 16, .heightSegments = 8, .tangents = false})), graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::cylinder({.topRadius = 0.15F, .bottomRadius = 0.15F, .height = 0.4F, .radialSegments = 16, .tangents = false}))};
        const graphics3d::Material3D plastic = graphics3d::Material3D::create({.roughness = 0.5F});
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::box({.size = {12.0F, 0.2F, 12.0F}, .tangents = false})), .materials = {graphics3d::Material3D::create({.roughness = 0.9F})}, .transform = math::Mat4::compose({0.0F, -0.1F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));

        // The 7 floats of each toy, its position and its rotation, as `physics3d::World::readTransforms` writes them.
        auto toys = std::make_shared<std::vector<graphics3d::MeshInstance3D>>();
        auto places = std::make_shared<std::vector<float>>(static_cast<std::size_t>(kToys) * graphics3d::RenderWorld3D::kTransformFloats);
        for (int index = 0; index < kToys; ++index) {
            const math::Color tint = math::Color::fromHsv(static_cast<float>(index % 12) / 12.0F, 0.6F, 0.9F);
            toys->push_back(world->add({.mesh = meshes[static_cast<std::size_t>(index % 3)], .materials = {plastic}, .tint = tint}));
            const std::span<float> place = std::span(*places).subspan(static_cast<std::size_t>(index) * graphics3d::RenderWorld3D::kTransformFloats, graphics3d::RenderWorld3D::kTransformFloats);
            const math::Quat rotation = math::Quat::fromAxisAngle(math::Vec3{1.0F, 1.0F, 0.0F}.getNormalized(), static_cast<float>(index) * 0.37F);
            place[0] = static_cast<float>(index % kSide) * 0.5F - 4.75F;
            place[1] = 0.2F + static_cast<float>(index / (kSide * kSide)) * 0.45F;
            place[2] = static_cast<float>(index / kSide % kSide) * 0.5F - 4.75F;
            place[3] = rotation.x;
            place[4] = rotation.y;
            place[5] = rotation.z;
            place[6] = rotation.w;
        }

        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}, .castsShadows = true, .shadowCascades = 4}));
        static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 9.0F, 11.0F};
        camera.lookAt({0.0F, 1.5F, 0.0F});
        camera.samples = 1;
        auto handOver = std::make_shared<HandOver>();

        // clang-format off
        measure(engine, gpu, "3D view, 4000 toys at rest", [world, camera, toys, places, handOver](core::Engine& current) {
            const auto started = std::chrono::steady_clock::now();
            world->writeTransforms(*toys, *places, {});
            handOver->milliseconds += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
            ++handOver->calls;
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        printHandOver(*handOver);
        *handOver = {};
        measure(engine, gpu, "3D view, 4000 moving toys", [world, camera, toys, places, handOver](core::Engine& current) {
            const auto frame = static_cast<float>(current.getClock().getFrameIndex());
            for (std::size_t first = 0; first < places->size(); first += graphics3d::RenderWorld3D::kTransformFloats) {
                (*places)[first + 1] += 0.01F * std::sin((*places)[first] + frame * 0.1F);
            }

            const auto started = std::chrono::steady_clock::now();
            world->writeTransforms(*toys, *places, {});
            handOver->milliseconds += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
            ++handOver->calls;
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on
        printHandOver(*handOver);
    }

    static void printHandOver(const HandOver& handOver) {
        BenchmarkTable::printValue("  Placing the toys in each frame, average ms", std::format("{:.3f}", handOver.milliseconds / std::max(handOver.calls, 1)));
    }

    // A lit floor that covers the screen under a sun and a hemisphere light, with one sample in each pixel, through a view whose effect writes no light of the screen and through one whose effect writes the occlusion image, so the difference is what the lit program pays to read the light of the screen, the occlusion image and the black texels of the reflections and the indirect light, on each pixel of the screen.
    static void measureScreenLight(core::Engine& engine, BenchmarkGpu& gpu) {
        graphics3d::MeshData3D floorData;
        floorData.positions = {{-60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, -60.0F}, {-60.0F, 0.0F, -60.0F}};
        floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
        floorData.indices = {0, 1, 2, 0, 2, 3};
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), floorData), .materials = {graphics3d::Material3D::create({.roughness = 0.5F})}}));
        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}}));
        static_cast<void>(world->addLight({.type = graphics3d::RenderWorld3D::LightType::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));

        graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
        const core::Connection plain = renderer.addEffect("benchmarkPlain", std::make_shared<ScreenLightProbe>(gpu::Device::ColorMask::None));
        const core::Connection screen = renderer.addEffect("benchmarkScreen", std::make_shared<ScreenLightProbe>(gpu::Device::ColorMask::Red));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 3.0F, 0.0F};
        camera.lookAt({0.0F, 0.0F, -1.0F});
        camera.samples = 1;
        for (const auto& [effect, name] : {std::pair{"benchmarkPlain", "3D view, lit floor, plain program"}, std::pair{"benchmarkScreen", "3D view, lit floor, light of the screen"}}) {
            camera.effects = {effect};
            // clang-format off
            measure(engine, gpu, name, [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }
    }

    // Ten thousand sprites in runs of one texture each, as an atlas per layer draws them, then the same sprites alternating textures, which breaks every batch.
    static void measureSprites(core::Engine& engine, BenchmarkGpu& gpu) {
        std::array<graphics::Texture, 4> textures;
        for (std::size_t index = 0; index < textures.size(); ++index) {
            textures[index] = engine.getGraphics().createTexture(graphics::Image(32, 32, math::Color{0.25F * static_cast<float>(index + 1), 0.5F, 0.8F, 1.0F}));
        }

        const graphics2d::Camera camera;
        for (const bool alternate : {false, true}) {
            // clang-format off
            measure(engine, gpu, alternate ? "Sprites, 10000 alternating 4 textures" : "Sprites, 10000 in runs of 4 textures", [&textures, &camera, alternate](core::Engine& current) {
                graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
                renderer.beginWorld(camera);

                for (int index = 0; index < 10000; ++index) {
                    const std::size_t texture = alternate ? static_cast<std::size_t>(index) % textures.size() : static_cast<std::size_t>(index) / 2500;
                    renderer.draw({.texture = textures[texture], .position = {static_cast<float>(index % 100) * 19.0F - 950.0F, static_cast<float>(index / 100) * 10.0F - 500.0F}, .size = {16.0F, 16.0F}, .rotation = static_cast<float>(index) * 0.01F});
                }
            });
            // clang-format on
        }

        // The same alternating sprites cut from one atlas that packs the four images at run time.
        animation2d::AtlasBuilder builder;
        for (std::size_t index = 0; index < textures.size(); ++index) {
            builder.add(std::to_string(index), std::make_shared<graphics::Image>(32, 32, math::Color{0.25F * static_cast<float>(index + 1), 0.5F, 0.8F, 1.0F}));
        }

        animation2d::AtlasBuilder::Packed packed = builder.pack({});
        graphics::Texture image = engine.getGraphics().createTexture(packed.image);
        const animation2d::SpriteAtlas atlas = animation2d::AtlasBuilder::finish(std::move(packed), image);
        // clang-format off
        measure(engine, gpu, "Sprites, 10000 alternating 4 atlas frames", [&atlas, &camera](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(camera);

            for (int index = 0; index < 10000; ++index) {
                const math::Rect2D source = atlas.getFrame(atlas.getFrameNames()[static_cast<std::size_t>(index) % 4]).source;
                renderer.draw({.texture = atlas.getTexture(), .source = source, .position = {static_cast<float>(index % 100) * 19.0F - 950.0F, static_cast<float>(index / 100) * 10.0F - 500.0F}, .size = {16.0F, 16.0F}, .rotation = static_cast<float>(index) * 0.01F});
            }
        });
        // clang-format on
    }

    // Draws 400 gems of 256 pixels that overlap across the screen, from an atlas that draws their rectangles and from one that traced their outlines, so the time of the GPU shows the fill that the transparent corners cost.
    static void measureOverdraw(core::Engine& engine, BenchmarkGpu& gpu) {
        auto gem = std::make_shared<graphics::Image>(256, 256);
        for (int row = 0; row < 256; ++row) {
            const int half = row < 128 ? row + 1 : 256 - row;
            gem->fill({128 - half, row, half * 2, 1}, math::Color::white());
        }

        const graphics2d::Camera camera;
        for (const std::size_t corners : {std::size_t{0}, std::size_t{8}}) {
            animation2d::AtlasBuilder builder;
            builder.add("gem", gem);
            animation2d::AtlasBuilder::Packed packed = builder.pack({.outlineCorners = corners});
            graphics::Texture image = engine.getGraphics().createTexture(packed.image);
            const auto atlas = std::make_shared<const animation2d::SpriteAtlas>(animation2d::AtlasBuilder::finish(std::move(packed), image));
            const std::string_view name = corners == 0 ? "Overdraw, 400 gems of 256 pixels as rectangles" : "Overdraw, 400 gems of 256 pixels through outlines";
            // clang-format off
            measure(engine, gpu, name, [atlas, &camera](core::Engine& current) {
                graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
                renderer.beginWorld(camera);
                const animation2d::SpriteFrame& frame = atlas->getFrame("gem");
                for (int index = 0; index < 400; ++index) {
                    renderer.draw({.texture = atlas->getTexture(), .source = frame.source, .position = {static_cast<float>(index % 20) * 96.0F - 912.0F, static_cast<float>(index / 20) * 54.0F - 513.0F}, .color = {1.0F, 1.0F, 1.0F, 0.5F}, .outline = frame.outline});
                }
            });
            // clang-format on
        }
    }

    // Packs 400 images of 8 to 72 pixels a side, trimmed, padded and extruded, as a game packs its art when it starts. The packing repeats after a few runs that warm it up, as the frames of the other rows do, so its time is that of the packing and not of the state that the rows before left the processor in, which a single run of a few milliseconds takes in.
    static void measurePacking() {
        animation2d::AtlasBuilder builder;
        for (int index = 0; index < 400; ++index) {
            const int width = 8 + (index * 37) % 65;
            const int height = 8 + (index * 53) % 65;
            auto image = std::make_shared<graphics::Image>(width, height);
            image->fill({1, 1, width - 2, height - 2}, math::Color::white());
            builder.add(std::to_string(index), std::move(image));
        }

        const animation2d::AtlasBuilder::Options options{.texture = {.filter = graphics::Texture::Filter::Linear}};
        for (int run = 0; run < kPackingWarmups; ++run) {
            static_cast<void>(builder.pack(options));
        }

        BenchmarkTable::measureCold("Packing 400 images into a linear atlas", kPackingRuns, [&builder, &options] { static_cast<void>(builder.pack(options)); });
        const animation2d::AtlasBuilder::Packed packed = builder.pack(options);
        BenchmarkTable::printValue("Size of the atlas in pixels", std::format("{} by {}", packed.image.getWidth(), packed.image.getHeight()));
    }

    static void measureShapes(core::Engine& engine, BenchmarkGpu& gpu) {
        // clang-format off
        measure(engine, gpu, "Shapes, 3000 circles, panels and lines", [](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (int index = 0; index < 1000; ++index) {
                const math::Vec2 place{static_cast<float>(index % 40) * 48.0F, static_cast<float>(index / 40) * 42.0F};
                renderer.drawCircle(place + math::Vec2{12.0F, 12.0F}, 10.0F, math::Color{0.9F, 0.4F, 0.2F, 1.0F});
                renderer.drawShape({.bounds = {place.x + 24.0F, place.y, 20.0F, 20.0F}, .radii = {4.0F, 4.0F, 4.0F, 4.0F}, .color = math::Color{0.2F, 0.3F, 0.5F, 1.0F}, .borderWidth = 1.0F, .borderColor = math::Color::white()});
                renderer.drawLine(place + math::Vec2{0.0F, 30.0F}, place + math::Vec2{44.0F, 36.0F}, 2.0F, math::Color{0.6F, 0.9F, 0.6F, 1.0F});
            }
        });
        // clang-format on
    }

    // A screen of circles under a bar, a card and a sheet of glass, and the same screen without the glass, so the difference is what the glass costs: the copy of the screen and the passes of each glass over its own region.
    static void measureGlass(core::Engine& engine, BenchmarkGpu& gpu) {
        for (const bool glass : {false, true}) {
            // clang-format off
            measure(engine, gpu, glass ? "Glass, a bar, a card and a sheet over shapes" : "Glass, the same shapes without the glass", [glass](core::Engine& current) {
                graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
                renderer.beginScreen();
                for (int index = 0; index < 400; ++index) {
                    const math::Vec2 place{static_cast<float>(index % 20) * 96.0F + 48.0F, static_cast<float>(index / 20) * 54.0F + 27.0F};
                    renderer.drawCircle(place, 22.0F, math::Color{0.9F, 0.5F, 0.2F + static_cast<float>(index % 5) * 0.15F, 1.0F});
                }

                if (!glass) {
                    return;
                }

                const graphics2d::Glass look{.blur = 24.0F, .saturation = 1.6F, .tint = math::Color{1.0F, 1.0F, 1.0F, 0.2F}, .rim = 0.6F, .refraction = 12.0F};
                renderer.drawGlass({.bounds = {60.0F, 40.0F, 1800.0F, 140.0F}, .radii = {70.0F, 70.0F, 70.0F, 70.0F}}, look);
                renderer.drawGlass({.bounds = {660.0F, 300.0F, 600.0F, 360.0F}, .radii = {40.0F, 40.0F, 40.0F, 40.0F}}, look);
                renderer.drawGlass({.bounds = {0.0F, 680.0F, 1920.0F, 400.0F}, .radii = {40.0F, 40.0F, 0.0F, 0.0F}}, look);
            });
            // clang-format on
        }
    }

    // Two hundred kept paths of curves, arcs and a hole, filled by the even-odd rule and stroked with round joins, and then one path whose commands change every frame, which tessellates every frame.
    static void measurePaths(core::Engine& engine, BenchmarkGpu& gpu) {
        std::vector<graphics2d::Path> paths(200);
        for (std::size_t index = 0; index < paths.size(); ++index) {
            graphics2d::Path& path = paths[index];
            const float bend = 10.0F + static_cast<float>(index % 7) * 4.0F;
            path.moveTo({0.0F, -40.0F});
            path.cubicTo({bend + 30.0F, -40.0F}, {40.0F, -bend}, {40.0F, 0.0F});
            path.quadraticTo({40.0F, 40.0F}, {0.0F, 40.0F});
            path.arc({0.0F, 0.0F}, 40.0F, math::Math::kHalfPi, math::Math::kPi);
            path.close();
            path.arc({0.0F, 0.0F}, 12.0F + bend * 0.5F, 0.0F, math::Math::kTau);
            path.close();
        }

        // clang-format off
        measure(engine, gpu, "Paths, 200 kept, filled and stroked", [&paths](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (std::size_t index = 0; index < paths.size(); ++index) {
                const math::Transform2D place = math::Transform2D::compose({static_cast<float>(index % 20) * 92.0F + 50.0F, static_cast<float>(index / 20) * 100.0F + 60.0F}, 0.0F, {1.0F, 1.0F});
                renderer.fillPath(paths[index], {.color = math::Color{0.3F, 0.5F, 0.9F, 1.0F}, .rule = graphics2d::Path::FillRule::EvenOdd}, {}, place);
                renderer.strokePath(paths[index], {.width = 3.0F, .color = math::Color::white(), .join = graphics2d::Stroke::Join::Round}, {}, place);
            }
        });
        // clang-format on

        graphics2d::Path wave;
        float time = 0.0F;
        // clang-format off
        measure(engine, gpu, "Paths, 1 changing every frame", [&wave, &time](core::Engine& current) {
            time += 1.0F / 60.0F;
            wave.clear();
            wave.moveTo({100.0F, 540.0F});

            for (int step = 0; step < 16; ++step) {
                const float x = 100.0F + static_cast<float>(step) * 110.0F;
                wave.quadraticTo({x + 55.0F, 540.0F + std::sin(time * 3.0F + static_cast<float>(step)) * 200.0F}, {x + 110.0F, 540.0F});
            }

            wave.lineTo({1860.0F, 1000.0F});
            wave.lineTo({100.0F, 1000.0F});
            wave.close();
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.fillPath(wave, {.color = math::Color{0.2F, 0.7F, 0.5F, 1.0F}});
            renderer.strokePath(wave, {.width = 4.0F, .color = math::Color::white(), .join = graphics2d::Stroke::Join::Round});
        });
        // clang-format on
    }

    // Labels that stay find their layouts in the cache of the font, and labels whose numbers change every frame lay out every frame.
    static void measureText(core::Engine& engine, BenchmarkGpu& gpu) {
        std::vector<std::string> labels;
        for (int index = 0; index < 200; ++index) {
            labels.push_back(std::format("Label number {} of the screen", index + 1));
        }

        // clang-format off
        measure(engine, gpu, "Text, 200 labels that stay", [&labels](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (std::size_t index = 0; index < labels.size(); ++index) {
                renderer.drawText(*current.getService<text::FontLibrary>().getDefaultFont(), labels[index], {static_cast<float>(index % 5) * 380.0F, static_cast<float>(index / 5) * 26.0F}, {.size = 20.0F});
            }
        });
        std::string changing;
        measure(engine, gpu, "Text, 200 labels that change every frame", [&changing](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (int index = 0; index < 200; ++index) {
                changing.clear();
                std::format_to(std::back_inserter(changing), "Score {} of player {}", current.getClock().getFrameIndex() * 7 + static_cast<std::uint64_t>(index), index);
                renderer.drawText(*current.getService<text::FontLibrary>().getDefaultFont(), changing, {static_cast<float>(index % 5) * 380.0F, static_cast<float>(index / 5) * 26.0F}, {.size = 20.0F});
            }
        });

        // Every frame draws a character that the font has not drawn before, as text that shows new characters does, so its atlas sends the GPU the region of one glyph.
        const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
        text::TrueTypeFont font(engine.getGraphics(), std::vector<std::uint8_t>(data.begin(), data.end()));
        char32_t next = U'!';
        std::string character;
        measure(engine, gpu, "Text, a new glyph every frame", [&font, &next, &character](core::Engine& current) {
            while (next < U'\U0000FFFF' && !font.hasGlyph(next)) {
                ++next;
            }

            character.clear();
            core::Utf8::append(character, next++);
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.drawText(font, character, {20.0F, 20.0F}, {.size = 32.0F});
        });
        // clang-format on
    }

    // Blocks of markup with colors, styles and an effect that moves every character every frame.
    static void measureRichText(core::Engine& engine, BenchmarkGpu& gpu) {
        const std::shared_ptr<text::RichTextRegistry> registry = engine.getService<text::TextPlugin>().getRegistry();
        measureBlocks(engine, gpu, "Rich text, 20 blocks with a wave", "A [b]bold[/b] word, a [color=#ff8040]colored[/color] one, [i]italics[/i] and a [wave]wave that moves[/wave] in a block that wraps its lines.");

        const text::KeyframeEffect hop({.keys = {{.time = 0.0F}, {.time = 0.25F, .offset = {0.0F, -8.0F}}, {.time = 0.5F}, {.time = 1.0F}}, .stagger = 0.05F});
        const core::Connection hopping = registry->addEffect("hop", [hop](const text::Effect::Run& run, const text::Effect::Parameters& parameters) { hop.apply(run, parameters); });
        measureBlocks(engine, gpu, "Rich text, 20 blocks hopping by keys", "[hop]A [b]bold[/b] word, a [color=#ff8040]colored[/color] one, [i]italics[/i] and letters that hop in a block that wraps its lines.[/hop]");
    }

    // Draws 20 blocks of the markup every frame, each moved forward by the time of a frame.
    static void measureBlocks(core::Engine& engine, BenchmarkGpu& gpu, std::string_view name, const std::string& markup) {
        const std::shared_ptr<text::RichTextRegistry> registry = engine.getService<text::TextPlugin>().getRegistry();
        std::vector<std::unique_ptr<text::RichText>> blocks;
        for (int index = 0; index < 20; ++index) {
            blocks.push_back(std::make_unique<text::RichText>(markup, text::RichTextOptions{.family = engine.getService<text::FontLibrary>().getDefaultFamily(), .size = 22.0F, .maxWidth = 420.0F}, registry));
        }

        // clang-format off
        measure(engine, gpu, name, [&blocks](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (std::size_t index = 0; index < blocks.size(); ++index) {
                blocks[index]->update(static_cast<float>(kFrameSeconds));
                renderer.drawRichText(*blocks[index], {static_cast<float>(index % 4) * 460.0F, static_cast<float>(index / 4) * 200.0F});
            }
        });
        // clang-format on
    }

    // A settings screen with a component of every common kind.
    static void measureInterface(core::Engine& engine, BenchmarkGpu& gpu) {
        auto& plugin = engine.getService<ui::Ui>();
        // clang-format off
        const std::shared_ptr<ui::Gui> gui = plugin.createGui(core::Json::parse(R"({"kind": "scroll", "children": [{"kind": "column", "padding": 20, "gap": 8, "children": [
            {"kind": "pageHeader", "title": "Settings of the whole app", "caption": "Everything that the app lets you change"},
            {"kind": "label", "text": "A label that wraps its text over the lines it needs to show it all"},
            {"kind": "row", "gap": 8, "children": [{"kind": "button", "text": "Accept everything"}, {"kind": "button", "text": "Cancel"}, {"kind": "chip", "text": "Filter chip"}, {"kind": "badge", "text": "12"}]},
            {"kind": "panel", "children": [{"kind": "slider", "value": 0.4}, {"kind": "rangeSlider", "low": 0.2, "high": 0.6}, {"kind": "progress", "value": 0.3, "text": "Downloading the new levels"}]},
            {"kind": "toggle", "text": "Music and sound effects", "checked": true}, {"kind": "checkbox", "text": "Show the hints of every level", "checked": true},
            {"kind": "textField", "value": "Typed text in the field", "placeholder": "Name"}, {"kind": "numberField", "value": 42}, {"kind": "stepper", "value": 3},
            {"kind": "combo", "items": [{"id": "a", "text": "Alpha channel"}, {"id": "b", "text": "Beta"}], "selected": "a"},
            {"kind": "segmentedControl", "items": [{"id": "a", "text": "Alpha"}, {"id": "b", "text": "Beta"}, {"id": "c", "text": "Gamma"}], "selected": "a"},
            {"kind": "radioGroup", "items": [{"id": "a", "text": "Alpha channel only"}, {"id": "b", "text": "Beta"}], "selected": "a"},
            {"kind": "circularProgress", "value": 0.6, "text": "60%"},
            {"kind": "tabs", "items": [{"id": "a", "text": "General settings"}, {"id": "b", "text": "Audio"}], "selected": "a", "children": [{"kind": "label", "text": "Tab one"}, {"kind": "label", "text": "Tab two"}]},
            {"kind": "list", "items": [{"id": "a", "text": "First row of the list"}, {"id": "b", "text": "Second row of the list"}, {"id": "c", "text": "Third row of the list"}]},
            {"kind": "card", "children": [{"kind": "richText", "text": "Some [b]bold[/b] and [color=#ff0000]red[/color] text inside a card"}]},
            {"kind": "settingsRow", "label": "Volume of the music", "caption": "Applies to every scene", "children": [{"kind": "slider", "value": 0.5}]},
            {"kind": "alert", "title": "Heads up", "message": "Something needs your attention right now"},
            {"kind": "table", "columns": [{"text": "Name of the player"}, {"text": "Score"}], "rows": [{"id": "one", "cells": ["Player number one", "120"]}, {"id": "two", "cells": ["Player number two", "95"]}]},
            {"kind": "divider"}, {"kind": "statusIndicator", "text": "Online and ready", "tone": "success"}, {"kind": "avatar", "name": "Ana Lima"}
        ]}]})"), ui::Placement::Screen);
        // clang-format on
        plugin.mount(gui);
        measure(engine, gpu, "Interface, a screen of 40 components", [](core::Engine&) {});
        plugin.unmount(*gui);
    }
};

thread_local bool RenderBenchmark::Allocations::counting = false;
thread_local std::uint64_t RenderBenchmark::Allocations::count = 0;
thread_local std::uint64_t RenderBenchmark::Allocations::total = 0;

int BenchmarkProgram::run(int argc, char** argv) {
    return BenchmarkGpu::run(argc, argv, &RenderBenchmark::run);
}

} // namespace haylen::bench

// The standard names the replaceable allocation functions, so the benchmark replaces them here, and they only forward to the counter and to `malloc` and `free`. The array and nothrow forms are replaced too, since a sanitizer that replaces the forms a program leaves out would free its own allocations with the `free` of these, while the aligned forms keep their own pair.
void* operator new(std::size_t size) {
    haylen::bench::RenderBenchmark::Allocations::record(size);

    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        return memory;
    }

    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    return operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    haylen::bench::RenderBenchmark::Allocations::record(size);
    return std::malloc(size == 0 ? 1 : size);
}

void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept {
    return operator new(size, tag);
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}
