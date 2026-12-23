#pragma once

#include <filesystem>
#include <optional>
#include <string>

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

    // Ends the capture that records and drops its callback, which never runs, as the app stops.
    void cancel(gpu::Device& gpu) noexcept;

    // Ends the capture that records on a device that was lost and hands the reason to its callback.
    void fail(gpu::Device& gpu, const std::string& reason);

    [[nodiscard]] bool isRecording() const noexcept {
        return pending.has_value();
    }

  private:
    struct Pending {
        int framesLeft = 0;
        Device::CaptureCallback done;
    };

    // Ends the capture that records, whose file nobody takes, and returns its callback, or an empty one while none records.
    [[nodiscard]] Device::CaptureCallback abandon(gpu::Device& gpu) noexcept;

    std::optional<Pending> pending;
};

} // namespace haylen::graphics
