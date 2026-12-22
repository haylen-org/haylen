#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the update of a tree of a hundred thousand 3D nodes on the CPU after every root moved and after a few moved, on one thread and on the job system.
class Node3DBenchmark final {
  public:
    static int run() {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-node3d-benchmark");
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
};

int BenchmarkProgram::run(int, char**) {
    return Node3DBenchmark::run();
}

} // namespace haylen::bench
