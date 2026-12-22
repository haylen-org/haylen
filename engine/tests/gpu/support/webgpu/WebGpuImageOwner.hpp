#pragma once

#include <webgpu/webgpu.h>

#include <chrono>
#include <cstdint>
#include <vector>

#include "gpu/support/ImageOwner.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::test {

// A `WGPUTexture` of the device of the test, as the textures of the subimages of the WebGPU binding of WebXR are, which the test reads through a buffer that it maps in turns of the event loop of the browser.
class WebGpuImageOwner final : public ImageOwner {
  public:
    WebGpuImageOwner(const gpu::NativeHandles& handles, int width, int height);
    ~WebGpuImageOwner() override;

    [[nodiscard]] gpu::Device::ExternalImage describe() const override;
    [[nodiscard]] std::vector<std::uint8_t> read() override;
    [[nodiscard]] ::testing::AssertionResult release() override;

  private:
    enum class Mapping : std::uint8_t {
        Waiting,
        Mapped,
        Failed,
    };

    static constexpr std::uint32_t kRowAlignment = 256;
    static constexpr std::chrono::seconds kMapTimeout{10};

    static void receiveMapping(WGPUMapAsyncStatus status, WGPUStringView message, void* first, void* second) noexcept;
    void destroy() noexcept;

    WGPUDevice device = nullptr;
    WGPUTexture texture = nullptr;
    int imageWidth = 0;
    int imageHeight = 0;
};

} // namespace haylen::test
