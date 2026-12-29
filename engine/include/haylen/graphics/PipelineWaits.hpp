#pragma once

#include <cstddef>

#include "haylen/gpu/Device.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::graphics {

class Device;

// Tells the passes of a picture whether their pipelines may compile in the background, and counts the draws that a frame leaves out until they compiled. A renderer whose passes stand in several classes reads the count before the first pass of a picture and after the last one, so it knows whether the picture is whole. The composer of a frame holds them, and the count starts at 0 in each frame.
class PipelineWaits final {
  public:
    explicit PipelineWaits(Device& graphics) noexcept;

    PipelineWaits(const PipelineWaits&) = delete;
    PipelineWaits& operator=(const PipelineWaits&) = delete;

    // Sets whether the picture that draws next may wait for its pipelines. One that nobody saw yet may, and one that already shows may not, so a new pass of it compiles inside the frame.
    void setPatient(bool value) noexcept;

    // The queue that the pipelines of the picture name in `gpu::Device::PipelineDesc::compileQueue`, or none for a picture that may not wait.
    [[nodiscard]] core::SerialQueue* getQueue() const noexcept;

    // Whether a pipeline that a renderer kept serves the picture. One that still compiles for another picture does not serve one that may not wait, which makes it again, while one that failed would fail again.
    [[nodiscard]] bool serves(gpu::Device::Pipeline kept) const;

    // Whether the draw that asks is left out, since its pipeline still compiles or failed to compile. One that compiles counts for a picture that may wait, while one that already shows goes on without the draw. One that failed never comes, and the device told why, so the picture is whole without its draw.
    [[nodiscard]] bool leavesOut(gpu::Device::Pipeline pipeline);

    // Leaves out a draw that waits for something else, such as the edges of a mesh that a job still finds.
    void add() noexcept;
    [[nodiscard]] std::size_t getCount() const noexcept;

    // Every draw that the frame left out, those of the pictures that already show too.
    [[nodiscard]] std::size_t getLeftOut() const noexcept;

    // Whether the device ever compiled a pipeline in the background. One that has each pipeline ready as it is made gives a picture nothing to wait for.
    [[nodiscard]] bool hasWaited() const noexcept;

    // Starts a frame, which left nothing out yet.
    void beginFrame() noexcept;

    // Takes the draws that were left out since the count was `value` out of the count, such as those of an image that the frame shows nowhere.
    void restore(std::size_t value) noexcept;

  private:
    Device& device;
    std::size_t count = 0;
    std::size_t leftOut = 0;
    bool waited = false;
    bool patient = true;
};

} // namespace haylen::graphics
