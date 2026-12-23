#include "support/BenchmarkGpu.hpp"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <format>
#include <numeric>
#include <string_view>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/graphics/Device.hpp"
#include "runtime/headless/Device.hpp"
#include "support/OffscreenSwapchain.hpp"

namespace haylen::bench {

BenchmarkGpu::BenchmarkGpu(const BenchmarkArguments& arguments) {
    const std::optional<std::string_view> name = arguments.find(kApiOption);
    if (!name) {
        return;
    }

    api = core::EnumNames<gpu::Api>::fromName(*name);
    if (!api || *api == gpu::Api::None) {
        throw std::invalid_argument(std::format("The name \"{}\" is not a graphics API, such as \"metal\", \"vulkan\" or \"direct3D12\".", *name));
    }
}

BenchmarkGpu::~BenchmarkGpu() = default;

// The output goes out unbuffered, so a benchmark whose output goes to a file or a pipe keeps every row it printed even when it stops early.
int BenchmarkGpu::run(int argc, char** argv, const std::function<int(BenchmarkGpu&)>& benchmark) {
    return run(argc, argv, {}, [&benchmark](BenchmarkGpu& gpu, const BenchmarkArguments&) { return benchmark(gpu); });
}

int BenchmarkGpu::run(int argc, char** argv, std::span<const std::string_view> options, const std::function<int(BenchmarkGpu&, const BenchmarkArguments&)>& benchmark) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    try {
        std::vector<std::string_view> names{kApiOption};
        names.insert(names.end(), options.begin(), options.end());
        const BenchmarkArguments arguments(argc, argv, names);
        BenchmarkGpu gpu(arguments);
        return benchmark(gpu, arguments);
    } catch (const std::invalid_argument& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return kInvalidArguments;
    } catch (const Unavailable& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return kUnavailable;
    } catch (const Lost& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return kLost;
    }
}

void BenchmarkGpu::install(platform::headless::Device& headless) {
    if (!api) {
        return;
    }

    width = static_cast<int>(headless.getFramebufferSize().x);
    height = static_cast<int>(headless.getFramebufferSize().y);
    headless.setGpuDeviceMaker([this] { return makeDevice(); });
}

void BenchmarkGpu::setPipelineCache(std::optional<gpu::PipelineFile::Location> value) {
    pipelineCache = std::move(value);
}

// The device draws without validation, as an app of the Release configuration does, and the surface of an API that draws through a context of OpenGL outlives it.
std::unique_ptr<gpu::Device> BenchmarkGpu::makeDevice() {
    try {
        surface = std::make_unique<test::OffscreenSurface>(*api);
        auto made = std::make_unique<OffscreenSwapchain>(gpu::Devices::create(*api, surface->getSurface(), {.pipelineCache = pipelineCache}), width, height);
        device = made.get();
        return made;
    } catch (const std::runtime_error& error) {
        throw Unavailable(std::format("The device of \"{}\" cannot start on this machine: {}", core::EnumNames<gpu::Api>::name(*api), error.what()));
    }
}

void BenchmarkGpu::printDevice(core::Engine& engine) const {
    const graphics::Device& graphics = engine.getGraphics();
    if (!api) {
        std::printf("Graphics API \"%.*s\": the null GPU device of the headless platform, so the frames measure the frame thread alone.\n", static_cast<int>(graphics.getApiName().size()), graphics.getApiName().data());
        return;
    }

    const std::string adapter = graphics.getAdapterName();
    std::printf("Graphics API \"%.*s\" on \"%s\", drawing every frame offscreen at %d by %d pixels.\n", static_cast<int>(graphics.getApiName().size()), graphics.getApiName().data(), adapter.c_str(), width, height);
}

void BenchmarkGpu::resetFrames() noexcept {
    frameTimes.clear();
    gpuTimes.clear();
}

void BenchmarkGpu::addFrame(core::Engine& engine, double milliseconds) {
    if (device != nullptr && device->isLost()) {
        throw Lost(std::format("The GPU lost the device of \"{}\", so the benchmark stops.", core::EnumNames<gpu::Api>::name(*api)));
    }

    frameTimes.push_back(milliseconds);

    if (const std::optional<gpu::Device::GpuFrameTime> time = engine.getGraphics().getGpuFrameTime(); time && time->frame != lastGpuFrame) {
        lastGpuFrame = time->frame;
        gpuTimes.push_back(time->seconds * 1000.0);
    }
}

std::array<BenchmarkTable::Column, 2> BenchmarkGpu::getColumns() const {
    const double total = std::accumulate(frameTimes.begin(), frameTimes.end(), 0.0);
    std::string frame = frameTimes.empty() ? std::string("-") : std::format("{:.3f}", total / static_cast<double>(frameTimes.size()));
    return {{{kColumns[0], std::move(frame)}, getGpuColumn()}};
}

BenchmarkTable::Column BenchmarkGpu::getGpuColumn() const {
    const double total = std::accumulate(gpuTimes.begin(), gpuTimes.end(), 0.0);
    return {kColumns[1], gpuTimes.empty() ? std::string("-") : std::format("{:.3f}", total / static_cast<double>(gpuTimes.size()))};
}

std::array<BenchmarkTable::Column, 3> BenchmarkGpu::getGpuPercentiles() const {
    std::vector<double> sorted = gpuTimes;
    std::ranges::sort(sorted);

    std::array<BenchmarkTable::Column, 3> columns{{{"GPU P50 ms", "-"}, {"GPU P95 ms", "-"}, {"GPU P99 ms", "-"}}};
    if (!sorted.empty()) {
        columns[0].value = std::format("{:.3f}", BenchmarkTable::getPercentile(sorted, 0.5));
        columns[1].value = std::format("{:.3f}", BenchmarkTable::getPercentile(sorted, 0.95));
        columns[2].value = std::format("{:.3f}", BenchmarkTable::getPercentile(sorted, 0.99));
    }

    return columns;
}

} // namespace haylen::bench
