#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/platform/native/AppNativeLibraries.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Draws each phase for a while with vsync off through the graphics API that the window starts with, which `--graphics-api` of the command line picks, and prints the wall time between frames through the table of every benchmark, which includes the GPU and displays that pace frames themselves, like macOS does. The GPU column is the time the GPU took for a frame, where the device measures it. The work column is the CPU time of the frame outside the submit step, where the renderer uploads and waits for the next drawable. Dynamic phases move every sprite every frame, and baked phases draw a static batch. The last phase loads textures in the background while it draws, and lasts until they are ready, so its frames show what finishing them on the frame thread within the upload budget of the asset manager costs.
class Sprites2DBenchmark final : public core::Application {
  public:
    void start(core::Engine& engine) override {
        registerNoise(engine);
        engine.getService<core::SceneManager>().push(std::make_shared<Stage>());
    }

  private:
    struct Phase {
        std::size_t sprites = 0;
        bool baked = false;
        int textures = 0;
    };

    // Images of noise that `content/noise.json` describes, decoded on a worker and made into a texture on the frame thread like a picture of the app, while their pixels differ by the seed of each load.
    static void registerNoise(core::Engine& engine) {
        graphics::Device& device = engine.getGraphics();
        // clang-format off
        engine.getAssets().addType<graphics::Texture, graphics::Image, graphics::TextureResource>({
            .name = "noise",
            .options = {"seed"},
            .normalize = [](const core::Json& options) { return core::Json{{"seed", options.at("seed").get<std::uint64_t>()}}; },
            .decode = [](assets::Manager::Request& request) {
                const int size = core::Json::parse(request.bytes).at("size").get<int>();
                std::vector<std::uint8_t> pixels(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4);
                std::uint64_t state = request.options.at("seed").get<std::uint64_t>();
                for (std::uint8_t& value : pixels) {
                    state = state * 6364136223846793005ULL + 1442695040888963407ULL;
                    value = static_cast<std::uint8_t>(state >> 56);
                }

                return graphics::Image(size, size, std::move(pixels));
            },
            .finalize = [&device](graphics::Image decoded, const assets::Manager::Request&) { return device.createTexture(decoded).getResource(); },
            .view = [](std::shared_ptr<graphics::TextureResource> resource) { return graphics::Texture(std::move(resource)); },
        }, {});
        // clang-format on
    }

    class Stage final : public core::Scene {
      public:
        void enter(core::Engine& engine, const core::Variant&) override {
            graphics::Device& graphics = engine.getGraphics();
            texture = graphics.createTexture(graphics::Image(4, 4, math::Color::white()));
            core::Log::info("Graphics API \"{}\" on \"{}\".", graphics.getApiName(), graphics.getAdapterName());
            BenchmarkTable::printTitles("Sprites on the GPU", kColumns);
            begin(engine);
        }

        void update(core::Engine& engine, float) override {
            const auto now = std::chrono::steady_clock::now();
            const Phase& current = kPhases[phaseIndex];
            if (frame == kWarmupFrames) {
                frameTimes.clear();
                workMilliseconds = 0.0;
                gpuSeconds = 0.0;
                gpuFrames = 0;
                loadTextures(engine, current.textures);
            } else if (frame > kWarmupFrames) {
                workMilliseconds += getWorkMilliseconds(engine.getProfiler());
                addGpuTime(engine);
                frameTimes.push_back(std::chrono::duration<double, std::milli>(now - previousFrame).count());
            }

            previousFrame = now;
            const bool measured = current.textures > 0 ? frame > kWarmupFrames && loadingTextures == 0 : frame == kWarmupFrames + kMeasuredFrames;
            if (measured) {
                finishPhase(engine);
                return;
            }

            ++frame;

            elapsed += 1.0F / 60.0F;

            if (!kPhases[phaseIndex].baked) {
                animate(engine);
            }
        }

        void render(core::Engine& engine) override {
            graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(camera);

            if (kPhases[phaseIndex].baked) {
                renderer.drawStatic(baked, {.offset = {std::sin(elapsed) * 8.0F, 0.0F}});
            } else {
                renderer.drawBatch(texture, sprites);
            }
        }

      private:
        static constexpr std::array<Phase, 7> kPhases{{{100'000, false, 0}, {100'000, true, 0}, {1'000'000, false, 0}, {1'000'000, true, 0}, {2'000'000, false, 0}, {2'000'000, true, 0}, {100'000, false, 48}}};
        static constexpr int kWarmupFrames = 30;
        static constexpr int kMeasuredFrames = 240;
        static constexpr std::size_t kParallelGrain = 16384;
        static constexpr std::array<std::string_view, 3> kColumns{"Msprites/s", "Work ms", "GPU ms"};

        [[nodiscard]] static double getWorkMilliseconds(const debug::Profiler& profiler) {
            double total = 0.0;
            for (const debug::ProfileSample& sample : profiler.getLastFrame()) {
                if (sample.depth == 0 && sample.name != "submit") {
                    total += sample.seconds * 1000.0;
                }
            }

            return total;
        }

        // Adds the time the GPU took for the last frame it finished, where the device measures it.
        void addGpuTime(core::Engine& engine) {
            if (const std::optional<gpu::Device::GpuFrameTime> time = engine.getGraphics().getGpuFrameTime(); time && time->frame != lastGpuFrame) {
                lastGpuFrame = time->frame;
                gpuSeconds += time->seconds;
                ++gpuFrames;
            }
        }

        void begin(core::Engine& engine) {
            const Phase& current = kPhases[phaseIndex];
            frame = 0;
            camera.position = {960.0F, 540.0F};
            origins.resize(current.sprites);
            sprites.resize(current.sprites);

            // Sprites cover the design area in a grid dense enough to hold every sprite of the phase.
            const auto columns = static_cast<std::size_t>(std::ceil(std::sqrt(static_cast<double>(current.sprites) * 1920.0 / 1080.0)));
            const float spacing = 1920.0F / static_cast<float>(columns);
            for (std::size_t index = 0; index < current.sprites; ++index) {
                origins[index] = {(static_cast<float>(index % columns) + 0.5F) * spacing, (static_cast<float>(index / columns) + 0.5F) * spacing};
                const float hue = static_cast<float>(index % 360) / 360.0F;
                sprites[index] = {.position = origins[index], .size = {3.0F, 3.0F}, .color = {0.4F + hue * 0.6F, 0.8F - hue * 0.5F, 1.0F - hue * 0.3F, 1.0F}};
            }

            baked = current.baked ? engine.getService<haylen::graphics2d::Renderer2D>().createStaticBatch(texture, sprites) : graphics2d::StaticSpriteBatch2D{};
        }

        void loadTextures(core::Engine& engine, int count) {
            loadingTextures = count;
            textures.clear();
            for (int index = 0; index < count; ++index) {
                // clang-format off
                const assets::Handle<graphics::Texture>& handle = textures.emplace_back(engine.getAssets().loadAsync<graphics::Texture>("noise", "noise.json", {.options = core::Json{{"seed", index + 1}}}));
                handle.onDone([this, &engine](const assets::Handle<graphics::Texture>& loaded) {
                    if (const assets::LoadError* failure = loaded.getError()) {
                        core::Log::error("A texture of the benchmark failed to load: {}", failure->what());
                        engine.quit(1);
                        return;
                    }

                    --loadingTextures;
                }, {});
                // clang-format on
            }
        }

        void animate(core::Engine& engine) {
            const float seconds = elapsed;
            // clang-format off
            engine.getJobs().parallelFor(0, sprites.size(), kParallelGrain, [this, seconds](std::size_t first, std::size_t last) {
                for (std::size_t index = first; index < last; ++index) {
                    const float offset = static_cast<float>(index % 1024) * 0.006F;
                    sprites[index].position = origins[index] + math::Vec2{std::sin(seconds * 2.0F + offset), std::cos(seconds * 1.5F + offset)} * 4.0F;
                }
            });
            // clang-format on
        }

        void finishPhase(core::Engine& engine) {
            const Phase& current = kPhases[phaseIndex];
            double total = 0.0;
            for (const double milliseconds : frameTimes) {
                total += milliseconds;
            }

            const auto frames = static_cast<double>(frameTimes.size());
            const double spritesPerSecond = static_cast<double>(current.sprites) * frames / total * 1000.0;
            const std::string kind = current.textures > 0 ? std::format("dynamic, {} textures", current.textures) : current.baked ? "baked" : "dynamic";
            const std::string gpu = gpuFrames == 0 ? std::string("-") : std::format("{:.2f}", gpuSeconds * 1000.0 / gpuFrames);
            const std::array<BenchmarkTable::Column, 3> columns{{
                {kColumns[0], std::format("{:.1f}", spritesPerSecond / 1'000'000.0)},
                {kColumns[1], std::format("{:.2f}", workMilliseconds / frames)},
                {kColumns[2], gpu},
            }};
            BenchmarkTable::addRow(std::format("{} sprites, {}", current.sprites, kind), frameTimes, columns);
            textures.clear();

            if (++phaseIndex == kPhases.size()) {
                engine.quit();
                return;
            }

            begin(engine);
        }

        graphics::Texture texture;
        graphics2d::Camera2D camera;
        std::vector<math::Vec2> origins;
        std::vector<graphics2d::SpriteInstance2D> sprites;
        graphics2d::StaticSpriteBatch2D baked;
        std::size_t phaseIndex = 0;
        int frame = 0;
        float elapsed = 0.0F;
        std::vector<double> frameTimes;
        double workMilliseconds = 0.0;
        double gpuSeconds = 0.0;
        int gpuFrames = 0;
        std::uint64_t lastGpuFrame = 0;
        std::chrono::steady_clock::time_point previousFrame;
        std::vector<assets::Handle<graphics::Texture>> textures;
        int loadingTextures = 0;
    };
};

} // namespace haylen::bench

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<haylen::bench::Sprites2DBenchmark>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}

// The benchmark times the engine alone, so it links no plugin of an app.
std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {
    return {};
}

// The benchmark draws sprites alone, so it links no optional plugin of the engine.
std::span<const haylen::core::AppPlugins::BuiltIn> haylen::core::AppPlugins::getBuiltIns() {
    return {};
}

// The benchmark links no native library.
void haylen::platform::AppNativeLibraries::add(haylen::platform::NativeLibraries&) {}
