#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkGpu.hpp"

namespace haylen::bench {

// Times node trees on the CPU: the update of a large 2D tree and of a large 3D tree after every root moved and after a few moved, on one thread and on the job system, and the draw of a large 2D tree with every node in view and with most of them culled. The frames that draw go through the null device of the headless platform or offscreen through the device that `--graphics-api` names, which adds the whole frame and the time of the GPU to their rows.
class NodeBenchmark final {
  public:
    static int run(BenchmarkGpu& gpu) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-node-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Node Benchmark", "identifier": "com.haylen.app.nodebenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("node-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });
        const graphics::Texture texture = engine.getGraphics().createTexture(graphics::Image(16, 16, math::Color::white()));

        gpu.printDevice(engine);
        std::printf("Workers of the job system: %zu\n", engine.getJobs().getWorkerCount());
        std::printf("%-62s %12s %8s %10s %10s\n", "Scene", "Average ms", "Frames", "Frame ms", "GPU ms");

        for (const bool parallel : {false, true}) {
            measureUpdate(engine, texture, parallel, 1);
            measureUpdate(engine, texture, parallel, 100);
        }

        for (const bool parallel : {false, true}) {
            measureUpdate3D(engine, parallel, 1);
            measureUpdate3D(engine, parallel, 100);
        }

        measureDraw(engine, gpu, texture, false);
        measureDraw(engine, gpu, texture, true);
        engine.stop();
        return 0;
    }

  private:
    static constexpr int kFrames = 240;
    static constexpr int kRoots = 1000;
    static constexpr int kChildren = 99;

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    // Prints a row, whose frame and GPU columns only rows that draw whole frames fill.
    static void report(const std::string& name, double milliseconds, const std::string& frame = "-", const std::string& gpu = "-") {
        std::printf("%-62s %12.3f %8d %10s %10s\n", name.c_str(), milliseconds, kFrames, frame.c_str(), gpu.c_str());
    }

    // A tree of `kRoots` units of a body and `kChildren` parts each, every node a sprite, spread over an area of 32000 by 32000 units.
    [[nodiscard]] static std::pair<std::shared_ptr<nodes2d::NodeTree2D>, std::vector<nodes2d::Node2D>> makeTree(core::Engine& engine, const graphics::Texture& texture) {
        nodes::NodesPlugin& plugin = engine.getService<nodes::NodesPlugin>();
        graphics2d::Graphics2DPlugin& graphics = engine.getService<graphics2d::Graphics2DPlugin>();
        const std::shared_ptr<const nodes::ComponentType> sprites = plugin.getComponentTypes().find("sprite2d");
        auto tree = plugin.createTree<nodes2d::NodeTree2D>();
        std::vector<nodes2d::Node2D> roots;
        for (int root = 0; root < kRoots; ++root) {
            const math::Vec2 place{static_cast<float>(root % 32) * 1000.0F, static_cast<float>(root / 32) * 1000.0F};
            roots.push_back(tree->add({.position = place}));
            graphics.setTexture(roots.back().addComponent(sprites), texture);
            for (int child = 0; child < kChildren; ++child) {
                const nodes2d::Node2D part = roots.back().add({.position = {static_cast<float>(child % 10) * 20.0F, static_cast<float>(child / 10) * 20.0F}, .rotation = 0.1F});
                graphics.setTexture(part.addComponent(sprites), texture);
            }
        }

        tree->update();
        return {std::move(tree), std::move(roots)};
    }

    // Moves every `stride`-th root each frame and times the update that follows.
    static void measureUpdate(core::Engine& engine, const graphics::Texture& texture, bool parallel, int stride) {
        auto [tree, roots] = makeTree(engine, texture);
        double total = 0.0;
        for (int frame = 0; frame < kFrames; ++frame) {
            for (std::size_t root = static_cast<std::size_t>(frame % stride); root < roots.size(); root += static_cast<std::size_t>(stride)) {
                roots[root].setRotation(static_cast<float>(frame) * 0.01F);
            }

            const auto start = std::chrono::steady_clock::now();
            tree->update(parallel ? &engine.getJobs() : nullptr);
            total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }

        const std::string moved = stride == 1 ? "every root moved" : "1 root in 100 moved";
        report("Update of 100000 nodes, " + moved + ", " + (parallel ? "job system" : "one thread"), total / kFrames);
    }

    // Moves every `stride`-th root of a 3D tree of `kRoots` roots with `kChildren` children each and times the update that follows, which computes the world matrices of the subtrees that moved.
    static void measureUpdate3D(core::Engine& engine, bool parallel, int stride) {
        const std::shared_ptr<nodes3d::NodeTree3D> tree = engine.getService<nodes::NodesPlugin>().createTree<nodes3d::NodeTree3D>();
        std::vector<nodes3d::Node3D> roots;
        for (int root = 0; root < kRoots; ++root) {
            roots.push_back(tree->add({.position = {static_cast<float>(root % 32) * 20.0F, 0.0F, static_cast<float>(root / 32) * -20.0F}}));
            for (int child = 0; child < kChildren; ++child) {
                (void)roots.back().add({.position = {static_cast<float>(child % 10) * 0.5F, static_cast<float>(child / 10) * 0.5F, 0.0F}, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), 0.1F)});
            }
        }

        tree->update();
        double total = 0.0;
        for (int frame = 0; frame < kFrames; ++frame) {
            for (std::size_t root = static_cast<std::size_t>(frame % stride); root < roots.size(); root += static_cast<std::size_t>(stride)) {
                roots[root].setRotation(math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(frame) * 0.01F));
            }

            const auto start = std::chrono::steady_clock::now();
            tree->update(parallel ? &engine.getJobs() : nullptr);
            total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }

        const std::string moved = stride == 1 ? "every root moved" : "1 root in 100 moved";
        report("Update of 100000 3D nodes, " + moved + ", " + (parallel ? "job system" : "one thread"), total / kFrames);
    }

    // Times the draw of the whole tree into a world canvas whose view covers every node, or a corner of 2000 by 1000 units.
    static void measureDraw(core::Engine& engine, BenchmarkGpu& gpu, const graphics::Texture& texture, bool culled) {
        auto [tree, roots] = makeTree(engine, texture);
        graphics2d::Graphics2DPlugin& graphics = engine.getService<graphics2d::Graphics2DPlugin>();
        graphics2d::Renderer2D& renderer = graphics.getRenderer();
        graphics2d::Camera camera;
        camera.anchor = graphics2d::Camera::Anchor::TopLeft;
        const math::Vec2 visible = engine.getService<graphics::Viewport>().getVisibleRect().getSize();
        const float zoom = culled ? visible.x / 2000.0F : std::min(visible.x, visible.y) / 33000.0F;
        camera.setMinZoom(0.01F);
        camera.setZoom({zoom, zoom});
        double total = 0.0;
        std::size_t drawn = 0;
        gpu.resetFrames();

        for (int frame = 0; frame < kFrames; ++frame) {
            const auto began = std::chrono::steady_clock::now();
            engine.getFrameComposer().beginFrame(engine.getService<graphics::Viewport>(), math::Color::black());
            renderer.beginWorld(camera);
            const auto start = std::chrono::steady_clock::now();
            drawn = graphics.drawTree(*tree).drawn;
            total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            engine.getFrameComposer().endFrame(engine.getWindow().isTransparent());
            gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
        }

        report("Draw of 100000 sprite nodes, " + std::to_string(drawn) + " in view", total / kFrames, gpu.formatFrameTime(), gpu.formatGpuTime());
    }
};

} // namespace haylen::bench

int main(int argc, char** argv) {
    return haylen::bench::BenchmarkGpu::run(argc, argv, &haylen::bench::NodeBenchmark::run);
}
