#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "gpu/support/ImageOwner.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::test {

// An `id<MTLTexture>` in private memory on the device of the test, as the textures of the drawables of Compositor Services are, which the test reads through a buffer that a blit fills on the queue of the device.
class MetalImageOwner final : public ImageOwner {
  public:
    MetalImageOwner(const gpu::NativeHandles& handles, int width, int height);
    ~MetalImageOwner() override;

    [[nodiscard]] gpu::Device::ExternalImage describe() const override;
    [[nodiscard]] std::vector<std::uint8_t> read() override;
    [[nodiscard]] ::testing::AssertionResult release() override;

  private:
    class Native;

    std::unique_ptr<Native> native;
    int imageWidth = 0;
    int imageHeight = 0;
};

} // namespace haylen::test
