#pragma once

#include <filesystem>
#include <optional>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics {

// The capture of the frames of the GPU device that records, with the frames it still records and the callback that receives its file.
class CaptureRequest final {
  public:
    // Starts recording the frames into the capture tool of the device. Throws `std::invalid_argument` for fewer than one frame, `std::logic_error` while another capture records, and `std::runtime_error` when the device has no capture tool or the tool refuses to start.
    void begin(gpu::Device& gpu, int frames, const std::filesystem::path& path, Device::CaptureCallback done);

    // Counts a submitted frame and ends the capture after its last one.
    void process(gpu::Device& gpu);

    // Ends the capture that records and drops its callback, which never runs.
    void cancel(gpu::Device& gpu) noexcept;

    [[nodiscard]] bool isRecording() const noexcept {
        return pending.has_value();
    }

  private:
    struct Pending {
        int framesLeft = 0;
        Device::CaptureCallback done;
    };

    std::optional<Pending> pending;
};

} // namespace haylen::graphics
