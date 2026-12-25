#pragma once

#include <gtest/gtest.h>

#include <memory>

#include "gpu/NullDevice.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::debug {

class GpuCaptureFixture : public ::testing::Test {
  protected:
    // An engine whose GPU device reports RenderDoc as its capture tool, which records the frames of each capture without writing a file.
    [[nodiscard]] test::EngineFixture::Options withCaptureTool(bool development = false) {
        // clang-format off
        return {.development = development, .gpuDevice = [this] {
            auto made = std::make_unique<gpu::NullDevice>(gpu::Language::None, gpu::NullDevice::getDefaultCapabilities(), gpu::Api::None, gpu::CaptureTool::RenderDoc);
            device = made.get();
            return made;
        }};
        // clang-format on
    }

    gpu::NullDevice* device = nullptr;
};

} // namespace haylen::debug
