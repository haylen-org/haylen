#pragma once

#include <array>
#include <chrono>
#include <functional>
#include <optional>
#include <string_view>

namespace haylen::core {
class Engine;
}

namespace haylen::bench {

class BenchmarkGpu;

// Times the whole frames of a benchmark that draws, each a real frame of the engine whose scene draws the subject of a row, and adds to the times of the row the time of the GPU, the draw calls, the instances, the uploads and the allocations of the frame thread.
class BenchmarkFrames final {
  public:
    using Draw = std::function<void(core::Engine&)>;

    static constexpr double kFrameSeconds = 1.0 / 60.0;

    // The titles of the columns that every row adds to its times.
    static constexpr std::array<std::string_view, 9> kColumns{"GPU ms", "GPU P50 ms", "GPU P95 ms", "GPU P99 ms", "Draws", "Instances", "Upload KB", "Allocs", "Alloc KB"};

    BenchmarkFrames(core::Engine& measured, BenchmarkGpu& device) noexcept;

    // Draws whole frames that warm the subject up and then those that the row times, or says in place of the row that the app stopped with an error or drew no whole frame in time.
    void measure(std::string_view name, Draw draw);

    // The milliseconds that the GPU took for the passes of one label in a frame and for every pass of that frame, each the median of the frames.
    struct PassTimes {
        double pass = 0.0;
        double frame = 0.0;
    };

    // Draws the frames of a subject and returns the times that the GPU took for its passes of the label, or nothing on a device that does not measure passes and for a subject that drew no whole frame in time.
    [[nodiscard]] std::optional<PassTimes> measurePass(std::string_view label, Draw draw);

    // Starts the app of the benchmark again and returns the milliseconds until its first whole frame, whose scene draws what the function makes for the new engine, or nothing when the app stopped with an error or drew no whole frame in time. The engine of before the call is gone.
    [[nodiscard]] static std::optional<double> measureStart(const std::function<Draw(core::Engine&)>& make);

  private:
    class DrawingScene;

    // Draws a subject until the frames that warm it up were whole, one after the other, and returns false when the app stopped with an error or drew no such frames in time.
    [[nodiscard]] bool warmUp(Draw draw);

    static constexpr int kWarmupFrames = 30;
    static constexpr int kFrames = 300;
    static constexpr std::chrono::seconds kStartTimeout{120};

    core::Engine& engine;
    BenchmarkGpu& gpu;
};

} // namespace haylen::bench
