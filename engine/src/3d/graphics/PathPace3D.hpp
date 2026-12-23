#pragma once

#include <cstdint>
#include <optional>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

// How many paths a view follows in a frame, which grows while the frames stay within their time and halves once one takes longer. It follows the time of the GPU where the device tells it, and the time between two frames elsewhere.
class PathPace3D final {
  public:
    static constexpr int kFirstPaths = 4096;
    static constexpr int kFewestPaths = 1024;
    static constexpr int kMostPaths = 1 << 22;

    // Hears the times of a new frame of the app, the last one that the GPU finished and the seconds since the frame before, against the seconds that a frame may take.
    void addFrame(const std::optional<gpu::Device::GpuFrameTime>& time, double interval, double budget) noexcept;

    [[nodiscard]] int getPaths() const noexcept {
        return paths;
    }

  private:
    // The frames on their way to the display when the count changes, whose times tell of the count before.
    static constexpr std::uint64_t kLateFrames = 4;

    // How far the time between two frames may pass the budget, since it follows the refreshes of the display.
    static constexpr double kIntervalSlack = 1.25;

    void follow(double load) noexcept;

    int paths = kFirstPaths;
    std::uint64_t heardFrame = 0;
    std::uint64_t staleFrame = 0;
    std::uint64_t lateFrames = 0;
};

} // namespace haylen::graphics3d
