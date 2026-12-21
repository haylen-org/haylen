#pragma once

#include <filesystem>
#include <memory>
#include <string_view>

#include "gpu/FrameRules.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The captures of the frames of one device through the capture tool that the process holds, which every device answers its capture calls with in the order of its rules, or the sentence that says what is missing when the process holds none.
class FrameCapture final {
  public:
    // A capture tool of a graphics API, which records every command of the device between a start and a finish.
    class Tool {
      public:
        virtual ~Tool() = default;

        [[nodiscard]] virtual Device::CaptureTool getKind() const noexcept = 0;

        // Starts recording into a file at the path, to which the tool adds its extension. Throws `std::runtime_error` when the tool does not start.
        virtual void start(const std::filesystem::path& path) = 0;

        // Ends the recording and returns the path of the file that the tool wrote. Throws `std::runtime_error` when the tool wrote no file.
        [[nodiscard]] virtual std::filesystem::path finish() = 0;
    };

    FrameCapture(std::unique_ptr<Tool> held, std::string_view absent) noexcept : tool(std::move(held)), missing(absent) {}

    [[nodiscard]] Device::CaptureSupport getSupport() const;

    // Starts a capture between passes. Throws `std::logic_error` with the sentence of what is missing without a tool, and leaves the rules without a capture when the tool does not start, so the app may capture again.
    void begin(FrameRules& rules, const std::filesystem::path& path);

    [[nodiscard]] std::filesystem::path end(FrameRules& rules);

  private:
    std::unique_ptr<Tool> tool;
    std::string_view missing;
};

} // namespace haylen::gpu
