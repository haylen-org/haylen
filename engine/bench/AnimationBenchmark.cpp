#include <lua.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/BatchAnimator2D.hpp"
#include "haylen/2d/graphics/AnimatedBatch2D.hpp"
#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/math/Color.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkLua.hpp"
#include "support/BenchmarkTable.hpp"
#include "support/BenchmarkProgram.hpp"

namespace haylen::bench {

// Times animation on the CPU: an animated batch of many sprites on one thread and on the job system, its draw inside whole frames, and a crowd animated from Lua with one animator per unit and with one animated batch. The frames that draw go through the null device of the headless platform or offscreen through the device that `--graphics-api` names, which adds the whole frame and the time of the GPU to their row.
class AnimationBenchmark final {
  public:
    static int run(BenchmarkGpu& gpu) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-animation-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Animation Benchmark", "identifier": "com.haylen.app.animationbenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("animation-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });
        const graphics::Texture texture = engine.getGraphics().createTexture(graphics::Image(256, 32, math::Color::white()));

        gpu.printDevice(engine);
        std::printf("Workers of the job system: %zu\n", engine.getJobs().getWorkerCount());
        BenchmarkTable::printTitles("Scene", BenchmarkGpu::kColumns);
        measureBatch(engine, texture, false);
        measureBatch(engine, texture, true);
        measureDraw(engine, gpu, texture);
        measureLua(engine, "2000 units with one sprite animator each, updated from Lua", R"(
            for index = 1, #benchmarkUnits do
                local unit = benchmarkUnits[index]
                unit.animator:update(1 / 60)
            end
        )");
        measureLua(engine, "2000 units of one animated batch, updated from Lua", "benchmarkCrowd:update(1 / 60)");
        engine.stop();
        return 0;
    }

  private:
    static constexpr int kFrames = 240;

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    // Fills a batch with 100000 walkers on a grid of 400 columns, 4 units apart.
    static void addWalkers(graphics2d::AnimatedBatch2D& batch, const graphics::Texture& texture) {
        batch.addAnimation("walk", animation2d::SpriteAnimation2D::fromGrid(texture, {.frameSize = {32.0F, 32.0F}, .framesPerSecond = 12.0F}));
        batch.reserve(100000);
        for (int index = 0; index < 100000; ++index) {
            (void)batch.add({.position = {static_cast<float>(index % 400) * 4.0F, static_cast<float>(index / 400) * 4.0F}}, "walk", 0.8F + static_cast<float>(index % 5) * 0.1F);
        }
    }

    static void measureBatch(core::Engine& engine, const graphics::Texture& texture, bool parallel) {
        graphics2d::AnimatedBatch2D batch(texture);
        addWalkers(batch, texture);
        std::vector<double> milliseconds;
        milliseconds.reserve(kFrames);
        for (int frame = 0; frame < kFrames; ++frame) {
            const auto start = std::chrono::steady_clock::now();
            batch.getAnimator().update(1.0F / 60.0F, parallel ? &engine.getJobs() : nullptr);
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }

        BenchmarkTable::addRow(std::string("Animated batch of 100000 sprites, ") + (parallel ? "job system" : "one thread"), milliseconds);
    }

    // Times the draw of the batch, which advances on the job system every frame, and the whole frames around it, with a camera that shows every sprite.
    static void measureDraw(core::Engine& engine, BenchmarkGpu& gpu, const graphics::Texture& texture) {
        graphics2d::AnimatedBatch2D batch(texture);
        addWalkers(batch, texture);
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
        graphics2d::Camera camera;
        camera.anchor = graphics2d::Camera::Anchor::TopLeft;
        const math::Vec2 visible = engine.getService<graphics::Viewport>().getVisibleRect().getSize();
        const float zoom = std::min(visible.x / 1600.0F, visible.y / 1000.0F);
        camera.setZoom({zoom, zoom});
        std::vector<double> milliseconds;
        milliseconds.reserve(kFrames);
        gpu.resetFrames();

        for (int frame = 0; frame < kFrames; ++frame) {
            const auto began = std::chrono::steady_clock::now();
            batch.getAnimator().update(1.0F / 60.0F, &engine.getJobs());
            engine.getFrameComposer().beginFrame(engine.getService<graphics::Viewport>(), math::Color::black());
            renderer.beginWorld(camera);
            const auto start = std::chrono::steady_clock::now();
            batch.draw(renderer);
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            engine.getFrameComposer().endFrame(engine.getWindow().isTransparent());
            gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
        }

        BenchmarkTable::addRow("Draw of an animated batch of 100000 sprites", milliseconds, gpu.getColumns());
    }

    // Builds 2000 units both ways on a sheet of 8 frames and times the body of a frame.
    static void measureLua(core::Engine& engine, const std::string& name, const std::string& body) {
        lua_State* L = engine.getService<lua::ScriptPlugin>().getState();
        // clang-format off
        const std::string setup = R"(
            local animation2d = require('haylen.animation2d')
            local graphics = require('haylen.graphics')
            local graphics2d = require('haylen.graphics2d')
            local sheet = graphics.newTexture(256, 32)
            local walk = animation2d.fromGrid(sheet, {frameWidth = 32, frameHeight = 32, framesPerSecond = 12})
            benchmarkUnits = {}
            benchmarkCrowd = animation2d.newAnimatedBatch(sheet, {walk = walk})
            for index = 1, 2000 do
                local sprite = graphics2d.newSprite(sheet, {x = index, y = 0})
                local animator = animation2d.newSpriteAnimator(sprite)
                animator:add('walk', walk)
                animator:play('walk')
                benchmarkUnits[index] = {animator = animator, sprite = sprite}
                benchmarkCrowd:add({x = index, y = 0, speed = 0.8 + (index % 5) * 0.1})
            end
            function benchmarkFrame()
        )" + body + R"(
            end
        )";
        // clang-format on
        if (!BenchmarkLua::run(L, setup.c_str())) {
            return;
        }

        if (!BenchmarkLua::measureFrames(L, name, "benchmarkFrame", kFrames)) {
            return;
        }

        (void)BenchmarkLua::run(L, "benchmarkUnits = nil benchmarkCrowd = nil collectgarbage()");
    }
};

int BenchmarkProgram::run(int argc, char** argv) {
    return BenchmarkGpu::run(argc, argv, &AnimationBenchmark::run);
}

} // namespace haylen::bench
