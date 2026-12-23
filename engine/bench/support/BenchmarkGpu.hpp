#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/PipelineFile.hpp"
#include "support/BenchmarkArguments.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::platform::headless {
class Device;
}

namespace haylen::bench {

// The GPU device that a benchmark of the renderer draws through: the null GPU device of the headless platform, which measures what the frame thread records without a GPU, or the device of the graphics API that the option `--graphics-api` names, which draws every frame offscreen on the GPU of this machine at the size of the framebuffer of the headless device.
class BenchmarkGpu final {
  public:
    // The exit status of a benchmark whose arguments it does not take, of one whose device cannot start on this machine, and of one whose device the GPU lost while it measured.
    static constexpr int kInvalidArguments = 2;
    static constexpr int kUnavailable = 3;
    static constexpr int kLost = 4;

    // The option that names the graphics API, which every benchmark that draws takes.
    static constexpr std::string_view kApiOption = "--graphics-api";

    // The titles of the columns of the whole frames that the rows of a benchmark of the renderer add to their times.
    static constexpr std::array<std::string_view, 2> kColumns{"Frame ms", "GPU ms"};

    // Thrown when the device of the API cannot start on this machine.
    class Unavailable final : public std::runtime_error {
      public:
        using std::runtime_error::runtime_error;
    };

    // Thrown when the GPU lost the device, such as in a reset of the GPU, since the frames that follow measure nothing.
    class Lost final : public std::runtime_error {
      public:
        using std::runtime_error::runtime_error;
    };

    // Takes the graphics API that the arguments name. Throws `std::invalid_argument` with the reason for a name that is not an API of the build.
    explicit BenchmarkGpu(const BenchmarkArguments& arguments);
    BenchmarkGpu(const BenchmarkGpu&) = delete;
    BenchmarkGpu& operator=(const BenchmarkGpu&) = delete;
    ~BenchmarkGpu();

    // Runs a benchmark with the device that its arguments name and returns its exit status, or `kInvalidArguments`, `kUnavailable` or `kLost` with the reason on the standard error.
    static int run(int argc, char** argv, const std::function<int(BenchmarkGpu&)>& benchmark);

    // Runs a benchmark that takes options of its own besides `--graphics-api`, which it reads from the arguments.
    static int run(int argc, char** argv, std::span<const std::string_view> options, const std::function<int(BenchmarkGpu&, const BenchmarkArguments&)>& benchmark);

    // Makes the apps that the headless device plays draw through the device of the API, when the arguments named one, and keeps the null device otherwise.
    void install(platform::headless::Device& headless);

    // Whether the frames draw through the device of an API instead of the null device.
    [[nodiscard]] bool isReal() const noexcept {
        return api.has_value();
    }

    // Makes the devices of the apps that start from now on keep their pipelines in the location, as the device of an app does, or keep none.
    void setPipelineCache(std::optional<gpu::PipelineFile::Location> value);

    // Prints the line that names the graphics API and the GPU that the frames of the engine draw through.
    void printDevice(core::Engine& engine) const;

    // Starts a measurement of whole frames, adds each frame once it ended with the CPU milliseconds it took and the time the GPU took for the last frame it finished, and gives the average milliseconds per frame as the columns of a row of the table, a dash where the measurement had no frame or nothing measures the GPU. Adding a frame throws `Lost` once the GPU lost the device.
    void resetFrames() noexcept;
    void addFrame(core::Engine& engine, double milliseconds);
    [[nodiscard]] std::array<BenchmarkTable::Column, 2> getColumns() const;
    [[nodiscard]] BenchmarkTable::Column getGpuColumn() const;

    // The median and the 95th and 99th percentiles of the milliseconds the GPU took for a frame since the measurement started, a dash where the device measures none.
    [[nodiscard]] std::array<BenchmarkTable::Column, 3> getGpuPercentiles() const;

    // The CPU milliseconds of each whole frame since the measurement started.
    [[nodiscard]] std::span<const double> getFrameTimes() const noexcept {
        return frameTimes;
    }

  private:
    [[nodiscard]] std::unique_ptr<gpu::Device> makeDevice();

    std::optional<gpu::Api> api;
    std::unique_ptr<test::OffscreenSurface> surface;
    std::optional<gpu::PipelineFile::Location> pipelineCache;
    gpu::Device* device = nullptr;
    int width = 0;
    int height = 0;
    std::vector<double> frameTimes;
    std::vector<double> gpuTimes;
    std::uint64_t lastGpuFrame = 0;
};

} // namespace haylen::bench
