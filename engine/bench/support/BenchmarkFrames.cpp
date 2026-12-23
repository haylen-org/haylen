#include "support/BenchmarkFrames.hpp"

#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "runtime/Player.hpp"
#include "support/BenchmarkAllocations.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Runs the drawing of a measurement inside a real frame.
class BenchmarkFrames::DrawingScene final : public core::Scene {
  public:
    explicit DrawingScene(Draw function) : draw(std::move(function)) {}

    void render(core::Engine& current) override {
        draw(current);
    }

  private:
    Draw draw;
};

BenchmarkFrames::BenchmarkFrames(core::Engine& measured, BenchmarkGpu& device) noexcept : engine(measured), gpu(device) {}

void BenchmarkFrames::measure(std::string_view name, Draw draw) {
    engine.getService<core::SceneManager>().replace(std::make_shared<DrawingScene>(std::move(draw)));

    for (int frame = 0; frame < kWarmupFrames; ++frame) {
        engine.frame(kFrameSeconds);
    }

    // The counters of the frame composer add up every renderer, so the rows of 2D and 3D read the same columns.
    std::uint64_t uploaded = 0;
    debug::Counters counters;
    BenchmarkAllocations::reset();
    gpu.resetFrames();

    for (int frame = 0; frame < kFrames; ++frame) {
        const auto started = std::chrono::steady_clock::now();
        BenchmarkAllocations::resume();
        engine.frame(kFrameSeconds);
        BenchmarkAllocations::pause();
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

    const std::size_t instances = counters.get("instances") + counters.get("instances3D");
    const std::array<BenchmarkTable::Column, 3> spread = gpu.getGpuPercentiles();
    const std::array<BenchmarkTable::Column, 9> columns{{
        gpu.getGpuColumn(),
        spread[0],
        spread[1],
        spread[2],
        {kColumns[4], std::to_string(counters.get("drawCalls"))},
        {kColumns[5], std::to_string(instances)},
        {kColumns[6], std::format("{:.1f}", static_cast<double>(uploaded) / kFrames / 1024.0)},
        {kColumns[7], std::format("{:.1f}", static_cast<double>(BenchmarkAllocations::getCount()) / kFrames)},
        {kColumns[8], std::format("{:.2f}", static_cast<double>(BenchmarkAllocations::getBytes()) / kFrames / 1024.0)},
    }};
    BenchmarkTable::addRow(name, gpu.getFrameTimes(), columns);
}

std::optional<double> BenchmarkFrames::measureStart(const std::function<Draw(core::Engine&)>& make) {
    const auto started = std::chrono::steady_clock::now();
    platform::Player::restart();
    core::Engine* current = platform::Player::getEngine();
    if (current == nullptr) {
        return std::nullopt;
    }

    current->getService<core::SceneManager>().replace(std::make_shared<DrawingScene>(make(*current)));
    while (std::chrono::steady_clock::now() - started < kStartTimeout) {
        current->frame(kFrameSeconds);
        if (current->getError() != nullptr) {
            return std::nullopt;
        }

        if (current->isFrameComplete()) {
            return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        }
    }

    return std::nullopt;
}

} // namespace haylen::bench
