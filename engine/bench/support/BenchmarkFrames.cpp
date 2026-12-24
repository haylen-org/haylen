#include "support/BenchmarkFrames.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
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
    if (!warmUp(std::move(draw))) {
        BenchmarkTable::printValue(name, engine.getError() != nullptr ? "Failed, the app stopped with the error above." : "Failed, no whole frame drew in time.");
        return;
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

// A view that still waits for its shaders or its pipelines draws nothing, so the warm frames count from the first whole one.
bool BenchmarkFrames::warmUp(Draw draw) {
    engine.getService<core::SceneManager>().replace(std::make_shared<DrawingScene>(std::move(draw)));
    const auto started = std::chrono::steady_clock::now();
    int warm = 0;
    while (warm < kWarmupFrames) {
        engine.frame(kFrameSeconds);
        if (engine.getError() != nullptr || std::chrono::steady_clock::now() - started > kStartTimeout) {
            return false;
        }

        warm = engine.isFrameComplete() ? warm + 1 : 0;
    }

    return true;
}

std::optional<BenchmarkFrames::PassTimes> BenchmarkFrames::measurePass(std::string_view label, Draw draw) {
    graphics::Device& graphics = engine.getGraphics();
    if (!graphics.getGpu().getCapabilities().passTiming) {
        return std::nullopt;
    }

    graphics.setPassTiming(true);
    if (!warmUp(std::move(draw))) {
        graphics.setPassTiming(false);
        return std::nullopt;
    }

    // The device hands the times of a frame over a few frames later, so a frame counts once, by its number.
    std::vector<double> passes;
    std::vector<double> totals;
    std::uint64_t last = 0;
    gpu.resetFrames();
    for (int frame = 0; frame < kFrames; ++frame) {
        engine.frame(kFrameSeconds);
        gpu.addFrame(engine, 0.0);
        const std::span<const gpu::Device::PassTime> times = graphics.getGpu().getPassTimes();
        if (times.empty() || times.front().frame == last) {
            continue;
        }

        last = times.front().frame;
        PassTimes measured{};
        for (const gpu::Device::PassTime& time : times) {
            measured.frame += time.seconds * 1000.0;
            measured.pass += time.label == label ? time.seconds * 1000.0 : 0.0;
        }

        passes.push_back(measured.pass);
        totals.push_back(measured.frame);
    }

    graphics.setPassTiming(false);
    if (engine.getError() != nullptr || passes.empty()) {
        return std::nullopt;
    }

    std::ranges::sort(passes);
    std::ranges::sort(totals);
    return PassTimes{.pass = BenchmarkTable::getPercentile(passes, 0.5), .frame = BenchmarkTable::getPercentile(totals, 0.5)};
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
