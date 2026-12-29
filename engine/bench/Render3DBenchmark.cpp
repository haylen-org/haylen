#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/animation/Skinning3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/LodGroup3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/MeshPool3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/graphics/VertexAnimation3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/particles/Cloth3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Fluid3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/PipelineFile.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec4.hpp"
#include "platform/SdkShaders.hpp"
#include "runtime/Player.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkFrames.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkMeshlets.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkRays.hpp"
#include "support/BenchmarkShaders.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times whole engine frames that draw views of 3D on the headless platform, through its null device or offscreen through the device that `--graphics-api` names, with the columns of `BenchmarkFrames`: lit boxes with shadows, effects and up to a thousand lamps, a million triangles, small triangles under a thousand lamps, meshes of a million triangles, a hundred thousand instances, hundreds of materials, spots with shadows, water, crowds, clips in the vertex stage, batches, skinned characters, the bodies of a physics world, gaussian splats, and the particles, liquids and cloths that compute programs move and the rays that they follow.
class Render3DBenchmark final {
  public:
    static int run(BenchmarkGpu& gpu) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-render3d-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Render 3D Benchmark", "identifier": "com.haylen.app.render3dbenchmark", "design": {"width": 1920, "height": 1080}})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        // The benchmark plays its package as the players of an SDK do, with the shader packages of 3D of the build, since rows of 3D without them would time frames that draw nothing.
        const std::optional<std::filesystem::path> shaders = BenchmarkShaders::find();
        if (!shaders) {
            std::fprintf(stderr, "The render benchmark of 3D found no shader packages of 3D of the build. Run it with \"haylen engine bench\", which builds them with it.\n");
            return 1;
        }

        const std::shared_ptr<io::Package> package = platform::SdkShaders::mount(std::make_shared<io::MemoryPackage>("render3d-benchmark", std::move(files)), shaders);
        core::Engine& first = app.play(package, [] { return std::make_unique<lua::Application>(); });

        gpu.printDevice(first);
        BenchmarkTable::printTitles("Scene", BenchmarkFrames::kColumns);
        measureStarts(gpu);
        core::Engine* started = platform::Player::getEngine();
        if (started == nullptr) {
            return 1;
        }

        core::Engine& engine = *started;
        BenchmarkFrames frames(engine, gpu);
        readShaders3D(engine);
        measureViews3D(engine, frames);
        measureTriangles3D(engine, frames);
        measureSmallTriangles3D(engine, frames);
        measureDenseMeshes3D(engine, frames);
        measureInstances3D(engine, frames);
        measureMeshes3D(engine, frames);
        measureMaterials3D(engine, frames);
        measureCuts3D(engine, frames);
        measureSpots3D(engine, frames);
        measureWater3D(engine, frames);
        measureCrowd3D(engine, frames);
        measureVertexAnimation3D(engine, frames);
        measureBatches3D(engine, frames);
        measureSkinning3D(engine, frames);
        measureBodies3D(engine, frames);
        measureSplats3D(engine, frames);
        measureParticles3D(engine, gpu, frames);
        // The null device brings no mesh back, so no tree of its world ever stands.
        if (gpu.isReal()) {
            BenchmarkRays(engine, frames).measure();
        }

        const bool failed = engine.getError() != nullptr;
        engine.stop();
        return failed ? 1 : 0;
    }

  private:
    // The starts that each row of the starts times.
    static constexpr int kStarts = 5;

    // The time that the compute programs of the particles have to compile and to fill the subject of a row.
    static constexpr std::chrono::seconds kFillTimeout{120};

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

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    // Starts of the app up to its first whole frame of a small scene of 3D, first each with an empty folder of pipelines and then each with the folder that the first start filled, so the difference is what the kept pipelines save, next to what the driver caches by itself. The null device compiles nothing, so it measures no start.
    static void measureStarts(BenchmarkGpu& gpu) {
        if (!gpu.isReal()) {
            return;
        }

        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "haylen-render3d-benchmark-pipelines";
        std::filesystem::remove_all(folder);
        for (const bool kept : {false, true}) {
            const std::string name = kept ? "Start to the first 3D frame, with the pipelines of an earlier start" : "Start to the first 3D frame, without kept pipelines";
            std::vector<double> times;
            for (int start = 0; start < kStarts; ++start) {
                gpu.setPipelineCache(gpu::PipelineFile::Location{.folder = folder / std::to_string(kept ? 0 : start), .build = "benchmark"});
                const std::optional<double> milliseconds = BenchmarkFrames::measureStart(&makeStartScene);
                if (!milliseconds) {
                    BenchmarkTable::printValue(name, "Failed, the app drew no whole frame.");
                    return;
                }

                times.push_back(*milliseconds);
            }

            const gpu::Device::PipelineCounts counts = platform::Player::getEngine()->getGraphics().getGpu().getPipelineCounts();
            BenchmarkTable::addRow(name, times);
            BenchmarkTable::printValue(name, std::format("{} pipelines compiled, {} restored", counts.compiled, counts.restored));
        }

        gpu.setPipelineCache(std::nullopt);
        std::filesystem::remove_all(folder);
    }

    // Surfaces that are opaque, masked and transparent, lit by a sun with shadows, with ambient occlusion.
    static BenchmarkFrames::Draw makeStartScene(core::Engine& engine) {
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Mesh3D sphere = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::sphere({.radius = 0.9F}));
        const std::array<graphics3d::Material3D, 3> materials{
            graphics3d::Material3D::create({.roughness = 0.6F}),
            graphics3d::Material3D::create({.roughness = 0.6F, .alphaMode = graphics3d::Material3D::AlphaMode::Mask}),
            graphics3d::Material3D::create({.baseColor = {0.4F, 0.6F, 1.0F, 0.5F}, .alphaMode = graphics3d::Material3D::AlphaMode::Blend}),
        };
        for (std::size_t index = 0; index < materials.size(); ++index) {
            const math::Vec3 place{static_cast<float>(index) * 2.0F - 2.0F, 0.0F, 0.0F};
            static_cast<void>(world->add({.mesh = sphere, .materials = {materials[index]}, .transform = math::Mat4::compose(place, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        }

        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}, .castsShadows = true}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 0.0F, 8.0F};
        camera.effects = {"ambientOcclusion"};
        // clang-format off
        return [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        };
        // clang-format on
    }

    // The views of 3D draw once the shader packages of 3D read on the I/O pool, so the benchmark reads them before it measures a view.
    static void readShaders3D(core::Engine& engine) {
        const graphics3d::Shaders3D& shaders = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getShaders();
        shaders.preload();
        while (!shaders.isLoaded()) {
            engine.frame(BenchmarkFrames::kFrameSeconds);
        }
    }

    // A 3D view of the whole screen: a floor and 768 lit boxes under a sun with four cascades of shadows and a hemisphere light, with one sample in each pixel and with the default count of the device, so the difference is what the samples of the view cost, then in stereo, a view for each of two eyes, then with the ambient occlusion of the view, which adds the G-buffer and its two passes, then with an outline around every surface, which adds the G-buffer, the mask, the search and the edge over the whole screen, and then in the row `lights-1000` with 1000 lamps over the boxes, all of which the view takes and its clusters hand to the surfaces they reach.
    static void measureViews3D(core::Engine& engine, BenchmarkFrames& frames) {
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
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 6.0F, 8.0F};
        camera.lookAt({0.0F, 0.0F, -12.0F});

        const int samples = engine.getService<haylen::graphics3d::Renderer3D>().getDefaultSamples();
        for (const int count : {1, samples}) {
            camera.samples = count;
            const std::string name = count == 1 ? std::string("3D view, 768 lit boxes with shadows, 1 sample") : std::format("3D view, 768 lit boxes with shadows, {} samples", count);
            // clang-format off
            frames.measure(name, [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }

        // The same view for two eyes side by side, each a view of its own, as an app shows on a 3D display.
        graphics3d::Camera3D eyes = camera;
        eyes.samples = samples;
        eyes.stereo = graphics3d::Camera3D::Stereo{};
        // clang-format off
        frames.measure(std::format("3D view, 768 lit boxes in stereo, {} samples", samples), [world, eyes](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, eyes);
        });
        // clang-format on

        graphics3d::Camera3D occluded = camera;
        occluded.samples = samples;
        occluded.effects = {"ambientOcclusion"};
        // clang-format off
        frames.measure(std::format("3D view, 768 lit boxes with occlusion, {} samples", samples), [world, occluded](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, occluded);
        });
        // clang-format on

        // Every surface of the view draws an outline of 3 points, so the mask, the search and the edge cover the whole screen.
        for (const graphics3d::MeshInstance3D instance : instances) {
            world->setOutline(instance, graphics3d::RenderWorld3D::Outline{.color = {1.0F, 0.8F, 0.2F, 1.0F}, .width = 3.0F});
        }

        camera.samples = samples;
        // clang-format off
        frames.measure(std::format("3D view, 768 lit boxes with outlines, {} samples", samples), [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on

        for (const graphics3d::MeshInstance3D instance : instances) {
            world->setOutline(instance, std::nullopt);
        }

        measureScreenLight(engine, frames);

        camera.samples = samples;
        int lamps = 0;
        for (const int count : {256, 1000}) {
            for (; lamps < count; ++lamps) {
                const math::Vec3 place{static_cast<float>(lamps % 40) * 1.3F - 26.0F, 1.6F, -static_cast<float>(lamps / 40) * 1.3F + 4.0F};
                const math::Color color{0.5F + 0.5F * static_cast<float>(lamps % 3) / 2.0F, 0.7F, 1.0F - 0.5F * static_cast<float>(lamps % 5) / 4.0F, 1.0F};
                static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .color = color, .intensity = 2.0F, .position = place, .range = 3.0F}));
            }

            // clang-format off
            frames.measure(std::format("lights-{}, 768 lit boxes, {} samples", count, samples), [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }

        // The camera turns a little in every frame, so the view lists the lights of its clusters again in every frame, through compute programs on a device with compute and on the CPU elsewhere.
        const auto turn = std::make_shared<float>(0.0F);
        // clang-format off
        frames.measure(std::format("lights-1000 turning, 768 lit boxes, {} samples", samples), [world, camera, turn](core::Engine& current) {
            *turn += 0.002F;
            graphics3d::Camera3D turned = camera;
            turned.lookAt({std::sin(*turn) * 4.0F, 0.0F, -12.0F});
            current.getService<haylen::graphics3d::Renderer3D>().render(world, turned);
        });
        // clang-format on
    }

    // A hundred spot lights that cast shadows, each over a box on a floor, with the tiles of the atlas that the cache keeps while nothing moves, then with one box that moves in every frame, which draws the tile of its spot alone, then with every spot moving, which draws every tile in every frame, and then still again with the soft shadows of the percentage-closer and variance filters. Last, the spots go out and a wide sun moves in every frame, whose four cascades fall from the boxes with the percentage-closer filter and then with the percentage-closer soft shadows.
    static void measureSpots3D(core::Engine& engine, BenchmarkFrames& frames) {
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
            spots.push_back(world->addLight({.type = lighting3d::Light3D::Type::Spot, .intensity = 30.0F, .position = place + math::Vec3{0.0F, 3.0F, 0.0F}, .range = 4.0F, .outerConeAngle = 0.7F, .castsShadows = true}));
        }

        graphics3d::Camera3D camera;
        camera.position = {0.0F, 12.0F, 8.0F};
        camera.lookAt({0.0F, 0.0F, -12.0F});
        // clang-format off
        frames.measure("3D view, 100 spots with shadows, still", [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on

        auto frame = std::make_shared<int>(0);
        // clang-format off
        frames.measure("3D view, 100 spots with shadows, 1 box moving", [world, camera, boxes, frame](core::Engine& current) {
            const float lift = 0.5F + 0.2F * static_cast<float>(++*frame % 2);
            world->setTransform(boxes[0], math::Mat4::compose({-10.95F, lift, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        frames.measure("3D view, 100 spots with shadows, all moving", [world, camera, spots, frame](core::Engine& current) {
            const float sway = ++*frame % 2 == 0 ? 0.05F : -0.05F;
            for (const graphics3d::LightInstance3D spot : spots) {
                lighting3d::Light3D light = world->getLight(spot);
                light.position.x += sway;
                world->setLight(spot, light);
            }

            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on

        for (const lighting3d::Light3D::ShadowFilter filter : {lighting3d::Light3D::ShadowFilter::Pcss, lighting3d::Light3D::ShadowFilter::Vsm}) {
            for (const graphics3d::LightInstance3D spot : spots) {
                lighting3d::Light3D light = world->getLight(spot);
                light.shadowFilter = filter;
                world->setLight(spot, light);
            }

            // clang-format off
            frames.measure(std::format("3D view, 100 spots with {} shadows, still", core::EnumNames<lighting3d::Light3D::ShadowFilter>::name(filter)), [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }

        for (const graphics3d::LightInstance3D spot : spots) {
            world->removeLight(spot);
        }

        const graphics3d::LightInstance3D sun = world->addLight({.intensity = 3.0F, .direction = {0.4F, -1.0F, -0.3F}, .castsShadows = true, .shadowCascades = 4, .shadowDistance = 60.0F, .sourceAngle = 0.1F});
        for (const lighting3d::Light3D::ShadowFilter filter : {lighting3d::Light3D::ShadowFilter::Pcf, lighting3d::Light3D::ShadowFilter::Pcss}) {
            // clang-format off
            frames.measure(std::format("3D view, a moving sun with four cascades of {} shadows", core::EnumNames<lighting3d::Light3D::ShadowFilter>::name(filter)), [world, camera, sun, filter, frame](core::Engine& current) {
                lighting3d::Light3D light = world->getLight(sun);
                light.shadowFilter = filter;
                light.direction.x = ++*frame % 2 == 0 ? 0.4F : 0.41F;
                world->setLight(sun, light);
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }
    }

    // The baseline of a large 3D world: ten thousand instances of a hundred kinds of rocks with three levels of detail each, spread over a field four hundred meters deep under a sun without shadows, seen by a camera that sees about a third of them, then with a draw distance of 80 meters on each rock, so the difference is what the culling by distance saves, before that with a ridge forty meters away whose occluder hides what lies behind it, so the difference is what the occluders save over the cost of drawing them on the CPU, and then with a bias of 0.5 on the levels of detail, which turns the far rocks coarse sooner, and last with the rocks in a hundred groups of levels that show one joined mesh in place of their hundred rocks from far away, so the difference is what the groups save over the cost of picking their levels.
    static void measureCrowd3D(core::Engine& engine, BenchmarkFrames& frames) {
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
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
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
        frames.measure("3D view, 10000 rocks of 100 kinds", draw);

        const graphics3d::MeshData3D ridge = graphics3d::Primitives3D::sphere({.radius = 1.0F, .widthSegments = 64, .heightSegments = 32, .tangents = false});
        const graphics3d::OccluderInstance3D occluder = world->addOccluder({.transform = math::Mat4::compose({0.0F, 0.0F, -40.0F}, math::Quat::identity(), {200.0F, 9.0F, 6.0F}), .mesh = graphics3d::OccluderMesh3D::create(ridge, {.triangles = 256})});
        frames.measure("3D view, 10000 rocks with a ridge that hides", draw);
        world->removeOccluder(occluder);

        for (const graphics3d::MeshInstance3D instance : instances) {
            world->setDrawDistance(instance, 0.0F, 80.0F);
        }

        frames.measure("3D view, 10000 rocks within 80 meters", draw);

        for (const graphics3d::MeshInstance3D instance : instances) {
            world->setLodBias(instance, 0.5F);
        }

        frames.measure("3D view, 10000 rocks, bias of detail 0.5", draw);

        const graphics3d::MeshData3D stone = graphics3d::Primitives3D::sphere({.radius = 0.7F, .widthSegments = 6, .heightSegments = 4, .tangents = false});
        static constexpr std::array<std::uint32_t, 1> kOneSlot{0};
        std::vector<graphics3d::MeshTools3D::PlacedMesh> stones;
        for (int index = 0; index < 100; ++index) {
            stones.push_back({.mesh = &stone, .transform = math::Mat4::fromLinear(math::Mat3::identity(), {static_cast<float>(index % 10) * 4.0F, 0.0F, -static_cast<float>(index / 10) * 4.0F}), .slots = kOneSlot});
        }

        const graphics3d::Mesh3D joined = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::MeshTools3D::merge(stones));
        std::vector<graphics3d::LodGroup3D> blocks;
        for (int block = 0; block < 100; ++block) {
            blocks.push_back(world->addLodGroup({.screenSizes = {0.4F}}));
            const math::Vec3 corner{static_cast<float>(block % 10) * 40.0F - 200.0F, 0.5F, -static_cast<float>(block / 10) * 40.0F};
            static_cast<void>(world->add({.mesh = joined, .materials = {materials[0]}, .transform = math::Mat4::fromLinear(math::Mat3::identity(), corner), .lodGroup = blocks.back(), .lodGroupLevel = 1}));
        }

        for (std::size_t index = 0; index < instances.size(); ++index) {
            world->setDrawDistance(instances[index], 0.0F, std::numeric_limits<float>::infinity());
            world->joinLodGroup(instances[index], {.group = blocks[index / 1000 * 10 + index % 100 / 10]});
        }

        frames.measure("3D view, 10000 rocks in 100 groups", draw);
    }

    // Ten thousand people of a stadium, capsules of 480 triangles near the camera with two levels of detail behind them, that each sway or jump at a time and a speed of their own through a texture of 32 frames, and the same people drawn still by the material of the engine, so the difference is what the vertex stage pays for the clips, while the columns of the CPU stay the same, since nothing runs for a clip there.
    static void measureVertexAnimation3D(core::Engine& engine, BenchmarkFrames& frames) {
        constexpr int kRow = 100;
        constexpr std::size_t kFrames = 16;
        const graphics3d::MeshData3D person = graphics3d::MeshTools3D::generateLods(graphics3d::Primitives3D::capsule({.radius = 0.25F, .height = 1.7F, .radialSegments = 16, .capSegments = 6, .heightSegments = 3, .tangents = false}), {.levels = 2, .ratio = 0.3F, .maxError = 1.0F, .screenSize = 0.2F});
        std::array<graphics3d::VertexAnimationData3D::Sequence, 2> clips{{{.name = "sway", .framesPerSecond = 16.0F}, {.name = "jump", .framesPerSecond = 16.0F}}};
        for (std::size_t frame = 0; frame < kFrames; ++frame) {
            const float turn = static_cast<float>(frame) / static_cast<float>(kFrames) * 2.0F * math::Math::kPi;
            graphics3d::VertexAnimationData3D::Frame sway = graphics3d::VertexAnimationData3D::Frame::fromMesh(person);
            graphics3d::VertexAnimationData3D::Frame jump = sway;
            for (std::size_t vertex = 0; vertex < person.positions.size(); ++vertex) {
                sway.positions[vertex].x += std::sin(turn) * 0.15F * (person.positions[vertex].y + 0.85F);
                jump.positions[vertex].y += std::max(std::sin(turn), 0.0F) * 0.4F;
            }

            clips[0].frames.push_back(std::move(sway));
            clips[1].frames.push_back(std::move(jump));
        }

        const graphics3d::VertexAnimation3D animation = graphics3d::VertexAnimation3D::create(engine.getGraphics(), graphics3d::VertexAnimationData3D::fromFrames(person, clips), "stadium");
        const graphics3d::Material3D still = graphics3d::Material3D::create({.baseColor = {0.7F, 0.5F, 0.35F, 1.0F}, .roughness = 0.8F});
        const graphics3d::Material3D moving = animation.makeMaterial(engine.getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("vertexAnimation"), still);
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        std::vector<graphics3d::MeshInstance3D> people;
        for (int index = 0; index < 10000; ++index) {
            const math::Vec3 place{static_cast<float>(index % kRow - kRow / 2) * 0.8F, 0.85F, -static_cast<float>(index / kRow) * 0.8F};
            const math::Vec4 playback = animation.getCustomData({.clip = static_cast<std::size_t>(index % 2), .speed = 0.8F + static_cast<float>(index % 7) * 0.07F, .time = static_cast<float>(index % 13) * 0.08F});
            people.push_back(world->add({.mesh = animation.getMesh(), .materials = {still}, .transform = math::Mat4::compose(place, {}, {1.0F, 1.0F, 1.0F}), .customData = playback}));
        }

        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 6.0F, 8.0F};
        camera.lookAt({0.0F, 0.0F, -30.0F});
        camera.samples = 1;
        // clang-format off
        const auto draw = [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        };
        // clang-format on
        frames.measure("3D view, 10000 people, still", draw);

        const std::vector<graphics3d::Material3D> materials{moving};
        for (const graphics3d::MeshInstance3D instance : people) {
            world->setMaterials(instance, materials);
        }

        frames.measure("3D view, 10000 people, each in a clip", draw);
    }

    // A 3D view of a sea of waves that covers the screen over a bank of sand that runs from the shore down to 6 meters under it, with the default samples of the device, once with a hard edge where the water meets the sand, once with a soft edge that fades the water over its first meter of depth, so the difference is what the fade costs, and once with 8 boxes that keep the water out on top of the soft edge, so the difference from the row before is what the boxes cost.
    static void measureWater3D(core::Engine& engine, BenchmarkFrames& frames) {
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
        const std::shared_ptr<graphics3d::Water3D> water = engine.getService<haylen::graphics3d::Graphics3DPlugin>().createWater({.material = sea, .waves = waves, .time = 1.0});
        world->addPart(water);
        const graphics3d::MeshData3D waterData = graphics3d::Primitives3D::plane({.size = {120.0F, 100.0F}, .widthSegments = kWaterSegments, .depthSegments = kWaterSegments, .tangents = false});
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), waterData), .materials = {sea}, .transform = math::Mat4::compose({0.0F, 0.0F, -30.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .castsShadows = false}));

        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}, .castsShadows = true}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 5.0F, 10.0F};
        camera.lookAt({0.0F, 0.0F, -10.0F});
        camera.samples = engine.getService<haylen::graphics3d::Renderer3D>().getDefaultSamples();
        // clang-format off
        const auto draw = [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        };
        // clang-format on
        frames.measure("3D water over a bank, hard edge", draw);

        options.softDistance = 1.0F;
        sea.setOptions(options);
        frames.measure("3D water over a bank, soft edge", draw);

        std::vector<math::Obb3D> boxes;
        for (std::size_t index = 0; index < graphics3d::Water3D::kMaxExclusions; ++index) {
            const math::Vec3 center{static_cast<float>(index % 4) * 6.0F - 9.0F, 0.0F, -static_cast<float>(index / 4) * 8.0F - 4.0F};
            boxes.push_back({.center = center, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(index) * 0.4F), .halfExtents = {1.5F, 0.5F, 0.8F}});
        }

        water->setExclusions(boxes);
        frames.measure("3D water over a bank, soft edge, 8 dry boxes", draw);

        // A boat that sails in a circle keeps its wake running in every frame.
        water->setExclusions({});
        // clang-format off
        const auto sail = [draw, water, time = 1.0](core::Engine& current) mutable {
            time += 1.0 / 60.0;
            const float turn = static_cast<float>(time);
            water->setTime(time);
            water->setPushers({{.center = {math::Math::cos(turn) * 6.0F, 0.0F, math::Math::sin(turn) * 6.0F - 6.0F}, .radius = 1.0F, .depth = 0.2F}});
            draw(current);
        };
        // clang-format on
        frames.measure("3D water over a bank, the wake of a boat", sail);
        water->setFlow({.velocity = {1.0F, 0.5F}});
        frames.measure("3D water over a bank, the wake of a boat in a current", sail);
        water->setFlow({});
        water->setPushers({});

        // The short waves of a wind run their programs in every frame that moves their time.
        water->setSpectrum(math::WaveSpectrum3D(math::WaveSpectrum3D::Options{}));
        // clang-format off
        const auto blow = [draw, water, time = 1.0](core::Engine& current) mutable {
            time += 1.0 / 60.0;
            water->setTime(time);
            draw(current);
        };
        // clang-format on
        frames.measure("3D water over a bank, the short waves of a wind", blow);

        // The water that transmits light draws once for each reflection, so the differences are what the search over the screen and the mirrored view cost.
        water->setWaves(waves);
        options.softDistance = 0.0F;
        options.alphaMode = graphics3d::Material3D::AlphaMode::Opaque;
        options.transmission = 1.0F;
        sea.setOptions(options);
        sea.set("water_transmission", std::array{0.85F, 1.5F, 4.0F, 0.0F});
        for (const graphics3d::Water3D::Reflections reflections : {graphics3d::Water3D::Reflections::Sky, graphics3d::Water3D::Reflections::Screen, graphics3d::Water3D::Reflections::Planar}) {
            water->setReflections(reflections);
            frames.measure(std::format("3D water over a bank, clear, {} reflections", core::EnumNames<graphics3d::Water3D::Reflections>::name(reflections)), draw);
        }

        // The water draws the picture of its caustics anew for each time, which the suns then shine through on every surface.
        // clang-format off
        const auto pass = [draw, water, time = 1.0](core::Engine& current) mutable {
            time += 1.0 / 60.0;
            water->setTime(time);
            draw(current);
        };
        // clang-format on
        water->setReflections(graphics3d::Water3D::Reflections::Sky);
        frames.measure("3D water over a bank, clear, in motion", pass);
        water->setCaustics(true);
        frames.measure("3D water over a bank, clear, in motion with caustics", pass);
        water->setCaustics(false);

        // The view from under the water, once as through air and once through the water, so the difference is what the water in front of the camera costs.
        camera.position = {0.0F, -2.0F, -60.0F};
        camera.lookAt({0.0F, -3.0F, -75.0F});
        // clang-format off
        const auto dive = [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        };
        // clang-format on
        water->setUnderwater(false);
        frames.measure("3D water over a bank, from below as through air", dive);
        water->setUnderwater(true);
        frames.measure("3D water over a bank, from below", dive);
    }

    // A 3D view of a hill of a quarter of a million gaussian splats of degree 1 and then of a million, each once with a camera that stays, whose order lasts, and once with one that goes around the hill, whose splats sort again in every frame, so the difference is what the sort costs, on the GPU where compute programs run and on the task pool elsewhere.
    static void measureSplats3D(core::Engine& engine, BenchmarkFrames& frames) {
        const gpu::Device::Capabilities& capabilities = engine.getGraphics().getGpu().getCapabilities();
        const bool holds = capabilities.getFormat(gpu::Device::PixelFormat::Rgba32Float).sample && capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float).sample && capabilities.getFormat(gpu::Device::PixelFormat::R32Float).sample;
        if (!holds) {
            std::puts("The device samples no images of floats, which hold the splats of a cloud, so the views of gaussian splats have no rows.");
            return;
        }

        for (const std::size_t count : {std::size_t{250000}, std::size_t{1000000}}) {
            const auto world = std::make_shared<graphics3d::RenderWorld3D>();
            const graphics3d::Splats3D cloud = graphics3d::Splats3D::create(engine.getGraphics(), makeSplatHill(count));
            world->setSplats(world->add({.mesh = cloud.getMesh(), .materials = {cloud.getMaterial()}}), cloud);
            for (const bool moves : {false, true}) {
                graphics3d::Camera3D camera;
                camera.position = {0.0F, 6.0F, 14.0F};
                camera.lookAt({0.0F, 1.0F, 0.0F});
                // clang-format off
                const auto draw = [world, camera, moves, turn = 0.0F](core::Engine& current) mutable {
                    if (moves) {
                        turn += 0.02F;
                        camera.position = {std::sin(turn) * 14.0F, 6.0F, std::cos(turn) * 14.0F};
                        camera.lookAt({0.0F, 1.0F, 0.0F});
                    }

                    current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
                };
                // clang-format on
                frames.measure(std::format("3D view, {} splats, {}", count, moves ? "camera that moves" : "still camera"), draw);
            }
        }
    }

    // Plays frames that update a subject until it is ready to be measured, and returns `false`, with the reason in place of the row, once the bound ran out or the app stopped with an error.
    [[nodiscard]] static bool playUntilReady(core::Engine& engine, std::string_view name, const std::function<void()>& update, const std::function<bool()>& isReady) {
        const auto began = std::chrono::steady_clock::now();
        while (!isReady()) {
            if (engine.getError() != nullptr || std::chrono::steady_clock::now() - began > kFillTimeout) {
                BenchmarkTable::printValue(name, "Failed, the compute programs moved nothing in time.");
                return false;
            }

            update();
            engine.frame(BenchmarkFrames::kFrameSeconds);
        }

        return true;
    }

    // Views of what compute programs move in every frame: a fountain of a million particles that add their light, which draw in any order, and one of a million that blend, so the difference is what their sort by depth costs, then a tank with a dam of liquid that breaks, with each of the two methods, and a wall of cloth in the wind. The null device moves nothing, so it measures none of them.
    static void measureParticles3D(core::Engine& engine, BenchmarkGpu& gpu, BenchmarkFrames& frames) {
        if (!gpu.isReal()) {
            return;
        }

        particles3d::Particles3DPlugin& plugin = engine.getService<particles3d::Particles3DPlugin>();
        const particles3d::Particles3DPlugin::Support support = plugin.getSupport();
        if (support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
            std::printf("The particles, the liquids and the cloths on the GPU have no rows. %s\n", support.reason.c_str());
            return;
        }

        measureEmitters3D(engine, frames, std::min<std::size_t>(1000000, support.maxParticles));
        measureFluids3D(engine, frames);
        measureCloth3D(engine, frames, 30, 20);
        measureCloth3D(engine, frames, 127, 127);
    }

    static void measureEmitters3D(core::Engine& engine, BenchmarkFrames& frames, std::size_t count) {
        for (const graphics3d::Material3D::Blend blend : {graphics3d::Material3D::Blend::Additive, graphics3d::Material3D::Blend::Normal}) {
            const particles3d::EmitterConfig3D config{.rate = static_cast<float>(count) * 0.55F, .maxParticles = count, .simulation = particles3d::EmitterConfig3D::Simulation::Gpu, .lifetime = {2.0F, 2.5F}, .speed = {4.0F, 9.0F}, .spread = 1.0F, .gravity = {0.0F, -9.81F, 0.0F}, .damping = 0.2F, .startSize = {0.01F, 0.02F}, .endSize = {0.005F, 0.01F}, .colors = {{0.9F, 0.6F, 0.2F, 0.6F}}, .shape = particles3d::EmitterConfig3D::Shape::Cone, .shapeSize = {1.0F, 0.0F, 0.0F}, .blend = blend};
            const std::shared_ptr<particles3d::ParticleEmitter3D> fountain = engine.getService<particles3d::Particles3DPlugin>().makeEmitter(config);
            const std::string name = std::format("3D view, {} particles on the GPU, {}", count, blend == graphics3d::Material3D::Blend::Additive ? "without a sort" : "sorted by depth");
            // clang-format off
            const auto update = [fountain] { fountain->update(static_cast<float>(BenchmarkFrames::kFrameSeconds)); };
            const auto isFull = [fountain, count] { return fountain->getCount() >= count / 10 * 9; };
            // clang-format on
            const auto world = std::make_shared<graphics3d::RenderWorld3D>();
            world->addPart(fountain);
            graphics3d::Camera3D camera;
            camera.position = {0.0F, 2.0F, 9.0F};
            camera.lookAt({0.0F, 2.0F, 0.0F});
            if (playUntilReady(engine, name, update, isFull)) {
                measureMotion3D(frames, name, world, camera, update);
            }
        }
    }

    static void measureFluids3D(core::Engine& engine, BenchmarkFrames& frames) {
        for (const particles3d::Fluid3D::Method method : {particles3d::Fluid3D::Method::Sph, particles3d::Fluid3D::Method::Mpm}) {
            const particles3d::Fluid3D::Options options{.box = {{-2.0F, 0.0F, -1.0F}, {2.0F, 2.0F, 1.0F}}, .method = method};
            const std::shared_ptr<particles3d::Fluid3D> liquid = engine.getService<particles3d::Particles3DPlugin>().makeFluid(options);
            liquid->fill({{-2.0F, 0.0F, -1.0F}, {0.0F, 1.6F, 1.0F}});
            const std::string name = std::format("3D view, liquid of {} particles on the GPU, {}", liquid->getCount(), core::EnumNames<particles3d::Fluid3D::Method>::name(method));
            measureMesh3D(engine, frames, name, liquid->getMesh(), [liquid] { liquid->update(static_cast<float>(BenchmarkFrames::kFrameSeconds)); });
        }
    }

    static void measureCloth3D(core::Engine& engine, BenchmarkFrames& frames, int widthSegments, int depthSegments) {
        const particles3d::Cloth3D::Options options{.pinnedBox = math::Box3D{{-2.0F, -0.01F, -1.01F}, {2.0F, 0.01F, -0.99F}}, .position = {0.0F, 1.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi), .wind = {1.0F, 0.0F, -4.0F}};
        const graphics3d::MeshData3D sheet = graphics3d::Primitives3D::plane({.size = {4.0F, 2.0F}, .widthSegments = widthSegments, .depthSegments = depthSegments, .tangents = false});
        const std::shared_ptr<particles3d::Cloth3D> cloth = engine.getService<particles3d::Particles3DPlugin>().makeCloth(sheet, options);
        const std::string name = std::format("3D view, cloth of {} points on the GPU", cloth->getPointCount());
        measureMesh3D(engine, frames, name, cloth->getMesh(), [cloth] { cloth->update(static_cast<float>(BenchmarkFrames::kFrameSeconds)); });
    }

    // Measures a lit mesh that the update moves in every frame, from the first shape that the compute programs gave it.
    static void measureMesh3D(core::Engine& engine, BenchmarkFrames& frames, const std::string& name, const graphics3d::Mesh3D& mesh, const std::function<void()>& update) {
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}}));
        static_cast<void>(world->add({.mesh = mesh, .materials = {graphics3d::Material3D::create({.baseColor = {0.3F, 0.5F, 0.8F, 1.0F}, .roughness = 0.4F, .doubleSided = true})}}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 2.0F, 5.0F};
        camera.lookAt({0.0F, 0.5F, 0.0F});
        const std::uint32_t made = mesh.getVersion();
        if (playUntilReady(engine, name, update, [mesh, made] { return mesh.getVersion() != made; })) {
            measureMotion3D(frames, name, world, camera, update);
        }
    }

    static void measureMotion3D(BenchmarkFrames& frames, const std::string& name, const std::shared_ptr<graphics3d::RenderWorld3D>& world, const graphics3d::Camera3D& camera, const std::function<void()>& update) {
        // clang-format off
        const auto draw = [world, camera, update](core::Engine& current) {
            update();
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        };
        // clang-format on
        frames.measure(name, draw);
    }

    // A hill of splats that lie flat on its slope, spread evenly by the golden angle, whose grass turns brighter toward its top.
    [[nodiscard]] static graphics3d::SplatData3D makeSplatHill(std::size_t count) {
        constexpr float kRadius = 8.0F;
        constexpr float kGoldenAngle = 2.3999632F;
        graphics3d::SplatData3D data;
        data.degree = 1;
        const float spacing = kRadius * std::sqrt(math::Math::kPi / static_cast<float>(count));
        for (std::size_t index = 0; index < count; ++index) {
            const float distance = kRadius * std::sqrt((static_cast<float>(index) + 0.5F) / static_cast<float>(count));
            const float angle = std::fmod(static_cast<float>(index) * kGoldenAngle, math::Math::kTau);
            const float height = 2.0F * (1.0F + std::cos(distance / kRadius * math::Math::kPi));
            data.positions.push_back({std::cos(angle) * distance, height * 0.5F, std::sin(angle) * distance});
            data.rotations.push_back(math::Quat::fromAxisAngle(math::Vec3::up(), angle));
            data.scales.push_back({spacing, spacing * 0.2F, spacing});
            data.opacities.push_back(index % 4 == 0 ? 0.5F : 0.95F);
            data.harmonics.push_back({-0.9F, 0.2F + 0.4F * height / 4.0F, -1.2F});
            data.harmonics.insert(data.harmonics.end(), {{0.05F, 0.1F, 0.0F}, {0.0F, 0.05F, 0.0F}, {0.1F, 0.1F, 0.05F}});
        }

        return data;
    }

    // A 3D view of 100 thousand lit boxes on a grid of 200 by 500 meters as the copies of two batches of 50 thousand, which draw in one call each in every pass, once with copies that stay and once with copies that all move each frame, so the difference is what writing and uploading the matrices of every copy costs.
    static void measureBatches3D(core::Engine& engine, BenchmarkFrames& frames) {
        constexpr int kColumns = 200;
        constexpr int kCopies = 50000;
        graphics3d::MeshData3D data;
        data.positions = {{-0.5F, -0.5F, -0.5F}, {0.5F, -0.5F, -0.5F}, {0.5F, 0.5F, -0.5F}, {-0.5F, 0.5F, -0.5F}, {-0.5F, -0.5F, 0.5F}, {0.5F, -0.5F, 0.5F}, {0.5F, 0.5F, 0.5F}, {-0.5F, 0.5F, 0.5F}};
        data.indices = {4, 5, 6, 4, 6, 7, 1, 0, 3, 1, 3, 2, 5, 1, 2, 5, 2, 6, 0, 4, 7, 0, 7, 3, 7, 6, 2, 7, 2, 3, 0, 1, 5, 0, 5, 4};
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(engine.getGraphics(), data);
        const graphics3d::Material3D clay = graphics3d::Material3D::create({.baseColor = {0.8F, 0.55F, 0.35F, 1.0F}, .roughness = 0.6F});
        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));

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
        frames.measure("3D view, batches of 100000 boxes", [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        frames.measure("3D view, batches of 100000 moving boxes", [world, camera, batches](core::Engine& current) {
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
    static void measureSkinning3D(core::Engine& engine, BenchmarkFrames& frames) {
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
            static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
        }

        graphics3d::Camera3D camera;
        camera.position = {0.0F, 4.0F, 6.0F};
        camera.lookAt({0.0F, 0.0F, -8.0F});
        camera.samples = 1;
        // clang-format off
        frames.measure("3D view, 500 characters of 64 joints on CPU", [cpuWorld, camera, rest, skin, bodies, palette = std::vector<math::Mat4>(kJoints), posed = rest, frame = 0](core::Engine& current) mutable {
            for (std::size_t index = 0; index < bodies.size(); ++index) {
                posePalette(palette, static_cast<float>(frame) * 0.05F + static_cast<float>(index) * 0.1F);
                animation3d::Skinning3D::applyLinear(skin, palette, {.positions = rest.positions, .normals = rest.normals, .skinnedPositions = posed.positions, .skinnedNormals = posed.normals});
                bodies[index].updateVertices(current.getGraphics(), posed, 0);
            }

            ++frame;
            current.getService<haylen::graphics3d::Renderer3D>().render(cpuWorld, camera);
        });
        frames.measure("3D view, 500 characters of 64 joints on GPU", [gpuWorld, camera, figures, palette = std::vector<math::Mat4>(kJoints), frame = 0](core::Engine& current) mutable {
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
    static void measureBodies3D(core::Engine& engine, BenchmarkFrames& frames) {
        constexpr int kToys = 4000;
        constexpr int kSide = 20;
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const std::array<graphics3d::Mesh3D, 3> meshes{graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::box({.size = {0.4F, 0.4F, 0.4F}, .tangents = false})), graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::sphere({.radius = 0.2F, .widthSegments = 16, .heightSegments = 8, .tangents = false})), graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::cylinder({.topRadius = 0.15F, .bottomRadius = 0.15F, .height = 0.4F, .radialSegments = 16, .tangents = false}))};
        const graphics3d::Material3D plastic = graphics3d::Material3D::create({.roughness = 0.5F});
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::box({.size = {12.0F, 0.2F, 12.0F}, .tangents = false})), .materials = {graphics3d::Material3D::create({.roughness = 0.9F})}, .transform = math::Mat4::compose({0.0F, -0.1F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));

        // The 7 floats of each toy, its position and its rotation, as `physics3d::PhysicsWorld3D::readTransforms` writes them.
        auto toys = std::make_shared<std::vector<graphics3d::MeshInstance3D>>();
        auto places = std::make_shared<std::vector<float>>(static_cast<std::size_t>(kToys) * graphics3d::RenderWorld3D::kTransformFloats);
        for (int index = 0; index < kToys; ++index) {
            const math::Color tint = math::Color::fromHsv(math::Math::kTau * static_cast<float>(index % 12) / 12.0F, 0.6F, 0.9F);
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
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 9.0F, 11.0F};
        camera.lookAt({0.0F, 1.5F, 0.0F});
        camera.samples = 1;
        auto handOver = std::make_shared<HandOver>();

        // clang-format off
        frames.measure("3D view, 4000 toys at rest", [world, camera, toys, places, handOver](core::Engine& current) {
            const auto started = std::chrono::steady_clock::now();
            world->writeTransforms(*toys, *places, {});
            handOver->milliseconds += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
            ++handOver->calls;
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        printHandOver(*handOver);
        *handOver = {};
        frames.measure("3D view, 4000 moving toys", [world, camera, toys, places, handOver](core::Engine& current) {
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
    static void measureScreenLight(core::Engine& engine, BenchmarkFrames& frames) {
        graphics3d::MeshData3D floorData;
        floorData.positions = {{-60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, -60.0F}, {-60.0F, 0.0F, -60.0F}};
        floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
        floorData.indices = {0, 1, 2, 0, 2, 3};
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), floorData), .materials = {graphics3d::Material3D::create({.roughness = 0.5F})}}));
        static_cast<void>(world->addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));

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
            frames.measure(name, [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }
    }

    // The sun and the sky of the rows that measure geometry and materials, without shadows.
    static void addDaylight(graphics3d::RenderWorld3D& world) {
        static_cast<void>(world.addLight({.intensity = 3.0F, .direction = {-1.0F, -2.0F, -1.0F}}));
        static_cast<void>(world.addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.55F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.35F, 0.28F, 0.2F, 1.0F}, .intensity = 0.8F}));
    }

    // A million triangles in 50 still spheres of 20000 triangles, all in view, without shadows.
    static void measureTriangles3D(core::Engine& engine, BenchmarkFrames& frames) {
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Mesh3D sphere = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::sphere({.radius = 0.9F, .widthSegments = 100, .heightSegments = 101, .tangents = false}));
        const graphics3d::Material3D stone = graphics3d::Material3D::create({.roughness = 0.7F});
        for (int index = 0; index < 50; ++index) {
            const math::Vec3 place{static_cast<float>(index % 10) * 2.0F - 9.0F, static_cast<float>(index / 10) * 2.0F - 4.0F, 0.0F};
            static_cast<void>(world->add({.mesh = sphere, .materials = {stone}, .transform = math::Mat4::compose(place, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        }

        addDaylight(*world);
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 0.0F, 12.0F};
        camera.samples = 1;
        // clang-format off
        frames.measure("3D view, 1 million still triangles", [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on
    }

    // The times that the GPU took for a wall of triangles of one size: the depth prepass, the color pass after it and the whole frame, in milliseconds.
    struct WallTimes {
        double prepass = 0.0;
        double color = 0.0;
        double frame = 0.0;
    };

    // A flat ground seen from straight above that fills the screen once, under a sun, a hemisphere light and a thousand lamps, with the depth prepass and ambient occlusion, split into squares of about 64, 8, 4 and 2 pixels. Every row shades the same pixels, so what the color pass takes more with small triangles, past the vertices and the edges that the prepass pays too, is the light that the GPU shades for pixels of the squares of two by two pixels that a triangle only touches, which a renderer that lights each pixel once after its surfaces drew does not pay.
    static void measureSmallTriangles3D(core::Engine& engine, BenchmarkFrames& frames) {
        constexpr float kHeight = 18.0F;
        const math::Vec2 screen{1920.0F, 1080.0F};
        const math::Vec2 size{kHeight * screen.x / screen.y, kHeight};
        graphics3d::Camera3D camera;
        camera.position = {0.0F, kHeight * 0.5F / std::tan(camera.fieldOfView * 0.5F), 0.0F};
        camera.lookAt({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F});
        camera.samples = 1;
        camera.effects = {"ambientOcclusion"};
        const graphics3d::Material3D lit = graphics3d::Material3D::create({.roughness = 0.6F});
        const graphics3d::Material3D unlit = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});

        std::optional<WallTimes> large;
        for (const int pixels : {64, 8, 4, 2}) {
            const graphics3d::Mesh3D wall = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::plane({.size = size, .widthSegments = 1920 / pixels, .depthSegments = std::max(1080 / pixels, 1), .tangents = false}));
            const std::shared_ptr<graphics3d::RenderWorld3D> world = makeWall(wall, lit);
            const std::shared_ptr<graphics3d::RenderWorld3D> plain = makeWall(wall, unlit);
            const std::string name = std::format("3D view, lit ground in squares of {} pixels", pixels);
            camera.depthPrepass = true;
            frames.measure(name, drawWorld(world, camera));

            // The prepass draws in the pass of the view, so its time is what it adds to a view of the same triangles without light.
            const std::optional<BenchmarkFrames::PassTimes> whole = frames.measurePass("haylen-view3d-pass", drawWorld(world, camera));
            const std::optional<BenchmarkFrames::PassTimes> prepassed = frames.measurePass("haylen-view3d-pass", drawWorld(plain, camera));
            camera.depthPrepass = false;
            const std::optional<BenchmarkFrames::PassTimes> bare = frames.measurePass("haylen-view3d-pass", drawWorld(plain, camera));
            if (!whole || !prepassed || !bare) {
                continue;
            }

            const double prepass = prepassed->pass - bare->pass;
            const WallTimes times{.prepass = prepass, .color = whole->pass - prepass, .frame = whole->frame};
            if (!large) {
                large = times;
            }

            const double wasted = times.color - large->color - (times.prepass - large->prepass);
            BenchmarkTable::printValue("  Prepass, color pass and frame, GPU ms", std::format("{:.3f}, {:.3f}, {:.3f}", times.prepass, times.color, times.frame));
            BenchmarkTable::printValue("  Light shaded past the pixels", std::format("{:.1f} % of the color pass of 64 pixels, {:.1f} % of the frame", wasted / large->color * 100.0, wasted / times.frame * 100.0));
        }
    }

    // A ground with a thousand lamps a meter over it, each of which lights a circle of it.
    static std::shared_ptr<graphics3d::RenderWorld3D> makeWall(const graphics3d::Mesh3D& mesh, const graphics3d::Material3D& material) {
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = mesh, .materials = {material}}));
        addDaylight(*world);
        for (int lamp = 0; lamp < 1000; ++lamp) {
            const math::Vec3 place{(static_cast<float>(lamp % 40) - 19.5F) * 0.8F, 1.0F, (static_cast<float>(lamp / 40) - 12.0F) * 0.72F};
            static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .color = {1.0F, 0.85F, 0.6F, 1.0F}, .intensity = 1.0F, .position = place, .range = 2.0F}));
        }

        return world;
    }

    static BenchmarkFrames::Draw drawWorld(const std::shared_ptr<graphics3d::RenderWorld3D>& world, const graphics3d::Camera3D& camera) {
        // clang-format off
        return [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        };
        // clang-format on
    }

    // Twenty statues of a million triangles each, knots and rocks with the levels of detail that an app gives them, which a camera walks between, so it sees some whole and others cut by its edges or behind their neighbors. The row draws them, and the lines under it tell how many triangles a culling of meshlets would leave out past the culling of whole statues, over sixteen places of the walk.
    static void measureDenseMeshes3D(core::Engine& engine, BenchmarkFrames& frames) {
        constexpr int kStations = 16;
        graphics3d::MeshData3D rock = graphics3d::Primitives3D::sphere({.radius = 1.0F, .widthSegments = 1000, .heightSegments = 500, .tangents = false});
        for (math::Vec3& position : rock.positions) {
            position = position * (1.0F + 0.12F * std::sin(position.x * 5.0F) * std::sin(position.y * 7.0F + 1.0F) * std::sin(position.z * 6.0F) + 0.01F * std::sin(position.x * 60.0F) * std::sin(position.y * 50.0F) * std::sin(position.z * 55.0F));
        }

        rock.generateNormals(math::Math::kPi);
        rock.recomputeBounds();
        const std::array<graphics3d::MeshData3D, 2> statues{
            graphics3d::MeshTools3D::generateLods(graphics3d::Primitives3D::torusKnot({.radius = 0.7F, .tube = 0.25F, .tubularSegments = 4000, .radialSegments = 125, .tangents = false}), {}),
            graphics3d::MeshTools3D::generateLods(rock, {}),
        };
        const BenchmarkMeshlets meshlets(statues);

        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const std::array<graphics3d::Mesh3D, 2> meshes{graphics3d::Mesh3D::create(engine.getGraphics(), statues[0]), graphics3d::Mesh3D::create(engine.getGraphics(), statues[1])};
        const graphics3d::Material3D stone = graphics3d::Material3D::create({.roughness = 0.7F});
        std::vector<BenchmarkMeshlets::Copy> copies;
        for (int index = 0; index < 20; ++index) {
            const math::Vec3 place{static_cast<float>(index % 5) * 3.0F - 6.0F, 1.1F, static_cast<float>(index / 5) * 3.0F - 4.5F};
            const math::Mat4 transform = math::Mat4::compose(place, math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(index) * 0.7F), {1.0F, 1.0F, 1.0F});
            const auto mesh = static_cast<std::size_t>(index % 2);
            copies.push_back({.mesh = mesh, .transform = transform});
            static_cast<void>(world->add({.mesh = meshes[mesh], .materials = {stone}, .transform = transform}));
        }

        // The camera walks the lanes between the rows of statues, around the middle ones, and looks along its way.
        addDaylight(*world);
        constexpr std::array<math::Vec3, 5> kTurns{{{4.5F, 1.7F, 3.0F}, {-4.5F, 1.7F, 3.0F}, {-4.5F, 1.7F, -3.0F}, {4.5F, 1.7F, -3.0F}, {4.5F, 1.7F, 3.0F}}};
        BenchmarkMeshlets::Count count{};
        std::vector<graphics3d::Camera3D> stations;
        for (int station = 0; station < kStations; ++station) {
            const auto side = static_cast<std::size_t>(station / 4);
            const math::Vec3 way = kTurns[side + 1] - kTurns[side];
            graphics3d::Camera3D camera;
            camera.position = kTurns[side] + way * (static_cast<float>(station % 4) / 4.0F);
            camera.lookAt(camera.position + way - math::Vec3{0.0F, 0.5F, 0.0F});
            camera.samples = 1;
            count += meshlets.count(copies, camera, {1920.0F, 1080.0F});
            stations.push_back(camera);
        }

        // clang-format off
        frames.measure("3D view, 20 meshes of a million triangles, walking", [world, stations, frame = std::size_t{0}](core::Engine& current) mutable {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, stations[frame++ / 20 % stations.size()]);
        });
        // clang-format on

        const auto drawn = static_cast<double>(std::max<std::uint64_t>(count.drawn, 1));
        const auto toShare = [drawn](std::uint64_t triangles) { return static_cast<double>(triangles) / drawn * 100.0; };
        BenchmarkTable::printValue("  Triangles of the statues, left by the culling of copies", std::format("{}, {}", count.whole / kStations, count.drawn / kStations));
        BenchmarkTable::printValue("  Of those, skipped by meshlets", std::format("{:.1f} %", toShare(count.outside + count.facingAway + count.hidden)));
        BenchmarkTable::printValue("  Out of the view, facing away, hidden", std::format("{:.1f} %, {:.1f} %, {:.1f} %", toShare(count.outside), toShare(count.facingAway), toShare(count.hidden)));
    }

    // A hundred thousand boxes, each an instance of its own, on a field around the camera, which sees a part of them and culls the rest, still and while it turns.
    static void measureInstances3D(core::Engine& engine, BenchmarkFrames& frames) {
        constexpr int kSide = 400;
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::box({.size = {0.6F, 0.6F, 0.6F}, .tangents = false}));
        const graphics3d::Material3D clay = graphics3d::Material3D::create({.baseColor = {0.8F, 0.55F, 0.35F, 1.0F}, .roughness = 0.6F});
        for (int index = 0; index < 100000; ++index) {
            const math::Vec3 place{static_cast<float>(index % kSide - kSide / 2) * 1.5F, 0.3F, static_cast<float>(index / kSide - 125) * 1.5F};
            static_cast<void>(world->add({.mesh = box, .materials = {clay}, .transform = math::Mat4::compose(place, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        }

        addDaylight(*world);
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 6.0F, 0.0F};
        camera.lookAt({0.0F, 0.0F, -30.0F});
        camera.samples = 1;
        // clang-format off
        frames.measure("3D view, 100000 instances with culling", [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        frames.measure("3D view, 100000 instances with culling, turning", [world, camera, turn = 0.0F](core::Engine& current) mutable {
            turn += 0.01F;
            camera.lookAt({std::sin(turn) * 30.0F, 0.0F, -std::cos(turn) * 30.0F});
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on
    }

    // A town of ten thousand houses, each a mesh of its own height, that share one material and never move: each mesh with buffers of its own, all of them in one pool, and joined as a model with the option `mergeStatic` joins them.
    static void measureMeshes3D(core::Engine& engine, BenchmarkFrames& frames) {
        constexpr int kSide = 100;
        graphics::Device& device = engine.getGraphics();
        const graphics3d::Material3D plaster = graphics3d::Material3D::create({.baseColor = {0.85F, 0.78F, 0.68F, 1.0F}, .roughness = 0.8F});
        const graphics3d::MeshPool3D pool = graphics3d::MeshPool3D::create(device, {.attributes = {graphics3d::MeshData3D::Semantic::Position, graphics3d::MeshData3D::Semantic::Normal, graphics3d::MeshData3D::Semantic::Uv0}});
        const auto separate = std::make_shared<graphics3d::RenderWorld3D>();
        const auto pooled = std::make_shared<graphics3d::RenderWorld3D>();
        const auto joined = std::make_shared<graphics3d::RenderWorld3D>();
        graphics3d::ModelData3D town;
        town.scenes.emplace_back();
        for (int index = 0; index < kSide * kSide; ++index) {
            const float height = 0.6F + 0.0002F * static_cast<float>(index);
            const math::Vec3 place{static_cast<float>(index % kSide - kSide / 2) * 1.5F, height * 0.5F, -static_cast<float>(index / kSide) * 1.5F};
            const math::Mat4 transform = math::Mat4::compose(place, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
            graphics3d::MeshData3D house = graphics3d::Primitives3D::box({.size = {0.9F, height, 0.9F}, .tangents = false});
            house.submeshes = house.getSubmeshes();
            static_cast<void>(separate->add({.mesh = graphics3d::Mesh3D::create(device, house), .materials = {plaster}, .transform = transform}));
            static_cast<void>(pooled->add({.mesh = graphics3d::Mesh3D::create(device, house, {.pool = &pool}), .materials = {plaster}, .transform = transform}));
            town.scenes.front().roots.push_back(town.nodes.size());
            town.nodes.push_back({.transform = {.position = place}, .mesh = town.meshes.size()});
            town.meshes.push_back({.data = std::move(house), .materials = {std::nullopt}});
        }

        town.mergeStaticMeshes();
        for (const graphics3d::ModelData3D::Mesh& mesh : town.meshes) {
            static_cast<void>(joined->add({.mesh = graphics3d::Mesh3D::create(device, mesh.data), .materials = {plaster}}));
        }

        graphics3d::Camera3D camera;
        camera.position = {0.0F, 30.0F, 25.0F};
        camera.lookAt({0.0F, 0.0F, -60.0F});
        camera.samples = 1;
        for (const auto& [world, name] : {std::pair{separate, "3D view, 10000 meshes of their own"}, std::pair{pooled, "3D view, 10000 meshes in one pool"}, std::pair{joined, "3D view, 10000 meshes joined"}}) {
            addDaylight(*world);
            // clang-format off
            frames.measure(name, [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }
    }

    // A pane in front of the five hundred spheres, by the row that measures it.
    struct Layer {
        const char* name;
        graphics3d::Mesh3D mesh;
        graphics3d::Material3D material;
    };

    // Five hundred spheres that each draw with a physically based material of their own, over eight textures of base color and eight of roughness and metal that the materials share in turns.
    static void measureMaterials3D(core::Engine& engine, BenchmarkFrames& frames) {
        constexpr std::size_t kTextures = 8;
        std::array<graphics::Texture, kTextures> colors;
        std::array<graphics::Texture, kTextures> surfaces;
        for (std::size_t index = 0; index < kTextures; ++index) {
            const float share = static_cast<float>(index) / static_cast<float>(kTextures - 1);
            colors[index] = engine.getGraphics().createTexture(graphics::Image(64, 64, math::Color::fromHsv(share * 0.875F * math::Math::kTau, 0.5F, 0.9F)), {.colorSpace = graphics::Texture::ColorSpace::Srgb});
            surfaces[index] = engine.getGraphics().createTexture(graphics::Image(64, 64, math::Color{1.0F, 0.3F + share * 0.6F, 1.0F - share, 1.0F}), {.colorSpace = graphics::Texture::ColorSpace::Linear});
        }

        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Mesh3D sphere = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::sphere({.radius = 0.45F, .widthSegments = 24, .heightSegments = 16, .tangents = false}));
        std::vector<graphics3d::Material3D> moving;
        for (int index = 0; index < 500; ++index) {
            const auto number = static_cast<std::size_t>(index);
            const float share = static_cast<float>(index) / 499.0F;
            const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = math::Color::fromHsv(share * math::Math::kTau, 0.3F, 1.0F), .baseColorTexture = colors[number % kTextures], .metallic = share, .roughness = 1.0F - share * 0.8F, .metallicRoughnessTexture = surfaces[number / kTextures % kTextures]});
            if (index % 5 < 2) {
                moving.push_back(material);
            }

            const math::Vec3 place{static_cast<float>(index % 25) - 12.0F, static_cast<float>(index / 25) - 9.5F, 0.0F};
            static_cast<void>(world->add({.mesh = sphere, .materials = {material}, .transform = math::Mat4::compose(place, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        }

        addDaylight(*world);
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 0.0F, 18.0F};
        camera.samples = 1;
        // clang-format off
        frames.measure("3D view, 500 materials", [world, camera](core::Engine& current) {
            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });

        // The app moves the roughness of 200 of the materials in every frame, so the difference from the row before is what the changes cost, those of the app and what the renderer keeps of each material.
        float roughness = 0.0F;
        frames.measure("3D view, 500 materials, 200 that change in every frame", [world, camera, moving, roughness](core::Engine& current) mutable {
            roughness = roughness < 0.9F ? roughness + 0.001F : 0.1F;
            for (graphics3d::Material3D& material : moving) {
                graphics3d::Material3D::Options options = material.getOptions();
                options.roughness = roughness;
                material.setOptions(options);
            }

            current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        });
        // clang-format on

        // A turned pane of glass covers the whole screen in front of the spheres, first as a thin wall, which bends nothing, and then as a slab two meters thick, so the difference is the search for what lies behind each pixel.
        graphics3d::MeshData3D paneData;
        paneData.positions = {{-60.0F, -60.0F, 0.0F}, {60.0F, -60.0F, 0.0F}, {60.0F, 60.0F, 0.0F}, {-60.0F, 60.0F, 0.0F}};
        paneData.normals.assign(4, {0.0F, 0.0F, 1.0F});
        paneData.indices = {0, 1, 2, 0, 2, 3};
        graphics3d::Material3D::Options glass{.roughness = 0.0F, .transmission = 1.0F, .thickness = 2.0F};
        const graphics3d::MeshInstance3D pane = world->add({.mesh = graphics3d::Mesh3D::create(engine.getGraphics(), paneData), .materials = {graphics3d::Material3D::create(glass)}, .transform = math::Mat4::compose({0.0F, 0.0F, 12.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), 0.6F), {1.0F, 1.0F, 1.0F})});
        for (const auto& [refraction, name] : {std::pair{graphics3d::Material3D::Refraction::Thin, "3D view, 500 materials behind thin glass"}, std::pair{graphics3d::Material3D::Refraction::Planar, "3D view, 500 materials behind thick glass"}}) {
            glass.refraction = refraction;
            world->setMaterials(pane, {graphics3d::Material3D::create(glass)});
            // clang-format off
            frames.measure(name, [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }

        // The same pane as one layer of each kind of program that can cut by clip planes. No plane cuts the first three, so they show what the check for planes costs each pixel, and a plane crosses the last one and keeps all that the screen shows, so its difference from the opaque layer is the cost of the cut. The soft layer is one particle that covers the screen, since only a surface shader fades softly, and its quad needs the texture coordinates that the other layers draw without.
        graphics3d::MeshData3D particleData = paneData;
        particleData.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        const graphics3d::Mesh3D particle = graphics3d::Mesh3D::create(engine.getGraphics(), particleData);
        graphics3d::Material3D soft = graphics3d::Material3D::create({.alphaMode = graphics3d::Material3D::AlphaMode::Blend, .softDistance = 1.0F, .shader = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("particle")});
        soft.set("particle_color", math::Color{1.0F, 1.0F, 1.0F, 0.5F});

        const graphics3d::Mesh3D plain = graphics3d::Mesh3D::create(engine.getGraphics(), paneData);
        const std::array<Layer, 4> layers{{
            {"3D view, 500 materials behind an opaque layer", plain, graphics3d::Material3D::create({.roughness = 1.0F})},
            {"3D view, 500 materials behind a masked layer", plain, graphics3d::Material3D::create({.roughness = 1.0F, .alphaMode = graphics3d::Material3D::AlphaMode::Mask})},
            {"3D view, 500 materials behind a soft layer", particle, soft},
            {"3D view, 500 materials behind an opaque layer that a plane cuts", plain, graphics3d::Material3D::create({.roughness = 1.0F, .clipPlanes = {{.normal = math::Vec3::up(), .distance = -50.0F}}})},
        }};
        for (const Layer& layer : layers) {
            world->setMesh(pane, layer.mesh);
            world->setMaterials(pane, {layer.material});
            // clang-format off
            frames.measure(layer.name, [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }
    }

    // A ball whose near half a plane takes away, so its opening covers the whole screen, first with the inside of its mesh and then with a cap over it, so the difference is the count of the faces of the mesh and the face of the cap.
    static void measureCuts3D(core::Engine& engine, BenchmarkFrames& frames) {
        const graphics3d::Mesh3D ball = graphics3d::Mesh3D::create(engine.getGraphics(), graphics3d::Primitives3D::sphere({.radius = 30.0F, .widthSegments = 128, .heightSegments = 64}));
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 0.0F, 6.0F};
        camera.samples = 1;
        for (const auto& [capped, name] : {std::pair{false, "3D view, a cut body"}, std::pair{true, "3D view, a cut body with its cap"}}) {
            const auto world = std::make_shared<graphics3d::RenderWorld3D>();
            const graphics3d::Material3D material = graphics3d::Material3D::create({.roughness = 1.0F, .doubleSided = true, .clipPlanes = {{.normal = {0.0F, 0.0F, -1.0F}}}, .clipCap = graphics3d::Material3D::ClipCap{.closes = capped}});
            static_cast<void>(world->add({.mesh = ball, .materials = {material}}));
            addDaylight(*world);
            // clang-format off
            frames.measure(name, [world, camera](core::Engine& current) {
                current.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            });
            // clang-format on
        }
    }
};

int BenchmarkProgram::run(int argc, char** argv) {
    return BenchmarkGpu::run(argc, argv, &Render3DBenchmark::run);
}

} // namespace haylen::bench
