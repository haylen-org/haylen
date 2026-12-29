#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/nodes/WorldCells3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "haylen/nodes/World.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the update of a tree of a hundred thousand 3D nodes on the CPU after every root moved and after a few moved, on one thread and on the job system, the cells of a large world around a viewer that stands still and one that flies, the instances of a prefab at places of their own and the writes of the values of components.
class Nodes3DBenchmark final {
  public:
    static int run() {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-nodes3d-benchmark");
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Node 3D Benchmark", "identifier": "com.haylen.app.node3dbenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("node3d-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });

        std::printf("Workers of the job system: %zu\n", engine.getJobs().getWorkerCount());
        BenchmarkTable::printTitles("Scene");
        for (const bool parallel : {false, true}) {
            measureUpdate3D(engine, parallel, 1);
            measureUpdate3D(engine, parallel, 100);
        }

        measureCells(engine);
        measurePrefabs(engine);
        engine.stop();
        return 0;
    }

  private:
    static constexpr int kFrames = 240;
    static constexpr int kRoots = 1000;
    static constexpr int kChildren = 99;

    // The cells of the large world stand on a square grid of this many cells of so many meters on each side, with as many nodes in each.
    static constexpr int kCellsPerSide = 256;
    static constexpr float kCellSize = 100.0F;
    static constexpr int kCellNodes = 100;
    static constexpr float kViewerSpeed = 100.0F;
    static constexpr double kFrameSeconds = 1.0 / 60.0;
    static constexpr int kLoadFrames = 6000;

    static constexpr int kPrefabParts = 12;
    static constexpr int kSpawns = 60;

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    // Moves every `stride`-th root of a 3D tree of `kRoots` roots with `kChildren` children each and times the update that follows, which computes the world matrices of the subtrees that moved.
    static void measureUpdate3D(core::Engine& engine, bool parallel, int stride) {
        const std::shared_ptr<nodes::World> world = engine.getService<nodes::NodesPlugin>().createWorld();
        const std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
        std::vector<nodes3d::Node3D> roots;
        for (int root = 0; root < kRoots; ++root) {
            roots.push_back(tree->add({.position = {static_cast<float>(root % 32) * 20.0F, 0.0F, static_cast<float>(root / 32) * -20.0F}}));
            for (int child = 0; child < kChildren; ++child) {
                static_cast<void>(roots.back().add({.position = {static_cast<float>(child % 10) * 0.5F, static_cast<float>(child / 10) * 0.5F, 0.0F}, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), 0.1F)}));
            }
        }

        tree->update();
        std::vector<double> milliseconds;
        for (int frame = 0; frame < kFrames; ++frame) {
            for (std::size_t root = static_cast<std::size_t>(frame % stride); root < roots.size(); root += static_cast<std::size_t>(stride)) {
                roots[root].setRotation(math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(frame) * 0.01F));
            }

            const auto start = std::chrono::steady_clock::now();
            tree->update(parallel ? &engine.getJobs() : nullptr);
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }

        const std::string moved = stride == 1 ? "every root moved" : "1 root in 100 moved";
        BenchmarkTable::addRow("Update of 100000 3D nodes, " + moved + ", " + (parallel ? "job system" : "one thread"), milliseconds);
    }

    [[nodiscard]] static std::shared_ptr<const nodes::Prefab> makeDistrict() {
        core::Json children = core::Json::array();
        for (int child = 0; child < kCellNodes; ++child) {
            children.push_back({{"name", "house" + std::to_string(child)}, {"position", {static_cast<float>(child % 10) * 10.0F, 0.0F, static_cast<float>(child / 10) * 10.0F}}});
        }

        return std::make_shared<const nodes::Prefab>(nodes::Prefab::parse({{"dimension", 3}, {"name", "district"}, {"children", std::move(children)}}));
    }

    // Loads the cells around a viewer in the middle of a world of as many cells as it holds, then times the update of the cells while the viewer stands, a shift of the origin of the world with everything that moves with it, and whole frames of the engine while the viewer flies and cells load before it and leave behind it.
    static void measureCells(core::Engine& engine) {
        auto& plugin = engine.getService<nodes::NodesPlugin>();
        const std::shared_ptr<nodes::World> world = plugin.createWorld();
        const std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
        nodes3d::WorldCells3D cells(plugin, engine.getAssets(), *tree, {.loadDistance = 250.0F, .unloadMargin = 50.0F});
        const std::shared_ptr<const nodes::Prefab> district = makeDistrict();
        for (int cell = 0; cell < kCellsPerSide * kCellsPerSide; ++cell) {
            const math::DVec3 corner{static_cast<double>(cell % kCellsPerSide) * kCellSize, 0.0, static_cast<double>(cell / kCellsPerSide) * kCellSize};
            cells.add({.name = "cell" + std::to_string(cell), .prefab = district, .position = corner, .bounds = {{}, {kCellSize, 20.0F, kCellSize}}});
        }

        std::array viewer{math::Vec3{kCellsPerSide * kCellSize * 0.5F, 2.0F, kCellsPerSide * kCellSize * 0.5F}};
        cells.update(viewer, 0.0F);
        for (int frame = 0; frame < kLoadFrames && cells.getProgress() < 1.0F; ++frame) {
            engine.frame(kFrameSeconds);
        }

        if (cells.getProgress() < 1.0F) {
            throw std::runtime_error("The cells around the viewer of the benchmark did not load in time.");
        }

        using State = nodes3d::WorldCells3D::State;
        const std::string size = "of " + std::to_string(cells.size()) + " cells, ";
        BenchmarkTable::printValue("Cells that stand around the viewer", std::to_string(cells.count(State::Loaded)));
        BenchmarkTable::measure("Update " + size + "viewer at rest", kFrames, [&] { cells.update(viewer, static_cast<float>(kFrameSeconds)); });

        // The origin goes one step away and comes back, so the cells around the viewer stay the same.
        double step = 64.0;
        // clang-format off
        BenchmarkTable::measure("Shift of the origin " + size + "viewer at rest", kFrames, [&] {
            tree->shiftOrigin({step, 0.0, 0.0});
            step = -step;
        });
        // clang-format on

        // clang-format off
        BenchmarkTable::measure("Frame " + size + "viewer at 100 m/s", kFrames * 4, [&] {
            viewer[0].x += kViewerSpeed * static_cast<float>(kFrameSeconds);
            cells.update(viewer, static_cast<float>(kFrameSeconds));
            engine.frame(kFrameSeconds);
        });
        // clang-format on
        BenchmarkTable::printValue("Cells that stand after the flight", std::to_string(cells.count(State::Loaded)));
        cells.destroy();
    }

    // Spawns enemies from a prefab of a body with parts that each hold a light, each at a place of its own, which only the root changes, and then writes a color and a number into components, as a script does through `Component::set`.
    static void measurePrefabs(core::Engine& engine) {
        const std::shared_ptr<nodes::World> world = engine.getService<nodes::NodesPlugin>().createWorld();
        core::Json parts = core::Json::array();
        for (int part = 0; part < kPrefabParts; ++part) {
            parts.push_back({{"name", "part" + std::to_string(part)}, {"position", {0.0F, static_cast<float>(part), 0.0F}}, {"components", {{"light3d", {{"color", "#FFFF8000"}, {"intensity", 2.0F}}}}}, {"data", {{"armor", part}, {"label", "a part of the enemy"}}}});
        }

        const nodes::Prefab enemy = nodes::Prefab::parse({{"dimension", 3}, {"name", "enemy"}, {"children", std::move(parts)}});
        std::vector<nodes::Node> enemies;
        // clang-format off
        BenchmarkTable::measure("Spawn of 100 prefabs of " + std::to_string(kPrefabParts + 1) + " nodes at places of their own", kSpawns, [&] {
            for (nodes::Node& spawned : enemies) {
                spawned.destroy();
            }

            enemies.clear();
            for (int place = 0; place < 100; ++place) {
                enemies.push_back(world->instantiate(enemy, {{"position", {static_cast<float>(place), 0.0F, 0.0F}}}));
            }
        });
        // clang-format on

        nodes::Component light = enemies.front().getChildren().front().findComponent(engine.getService<nodes::NodesPlugin>().getComponentTypes().find("light3d"));
        float level = 0.0F;
        // clang-format off
        BenchmarkTable::measure("Write of 1000 colors and 1000 numbers of a component", kSpawns, [&] {
            for (int write = 0; write < 1000; ++write) {
                level += 0.001F;
                light.set("color", core::Variant::fromColor({1.0F, level, 0.5F, 1.0F}));
                light.set("intensity", core::Variant::fromNumber(level));
            }
        });
        // clang-format on
    }
};

int BenchmarkProgram::run(int, char**) {
    return Nodes3DBenchmark::run();
}

} // namespace haylen::bench
