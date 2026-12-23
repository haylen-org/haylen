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
    MetalImageOwner(const gpu::NativeHandles& handles, const Layout& value);
    ~MetalImageOwner() override;

    [[nodiscard]] std::vector<std::uint8_t> read(int layer) override;
    [[nodiscard]] ::testing::AssertionResult release() override;

  protected:
    [[nodiscard]] std::uint64_t getHandle() const override;

  private:
    class Native;

    std::unique_ptr<Native> native;
};

} // namespace haylen::test
