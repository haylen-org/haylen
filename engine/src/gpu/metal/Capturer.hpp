#pragma once

#import <Metal/Metal.h>

#include <filesystem>
#include <memory>
#include <string_view>

#include "gpu/FrameCapture.hpp"

namespace haylen::gpu::metal {

// Captures every command queue of the Metal device through its frame capture, which writes `.gputrace` documents, when Metal lets the process write them.
class Capturer final : public FrameCapture::Tool {
  public:
    static constexpr std::string_view kMissing = "Metal writes GPU traces only for an app that starts with the environment variable \"MTL_CAPTURE_ENABLED\" set to 1 or the key \"MetalCaptureEnabled\" set to true in its \"Info.plist\". The Debug runs of \"haylen app run\" start the app with the variable, so run the app with it, or set one of them.";

    // The capturer of the device, or null when Metal writes no GPU traces for the process.
    [[nodiscard]] static std::unique_ptr<Capturer> find(id<MTLDevice> device);

    [[nodiscard]] Device::CaptureTool getKind() const noexcept override {
        return Device::CaptureTool::MetalFrameCapture;
    }

    // Metal writes the document of the path with the extension `.gputrace`, which must not exist yet.
    void start(const std::filesystem::path& path) override;
    [[nodiscard]] std::filesystem::path finish() override;

  private:
    explicit Capturer(id<MTLDevice> captured) noexcept : device(captured) {}

    id<MTLDevice> device = nil;
    std::filesystem::path document;
};

} // namespace haylen::gpu::metal
