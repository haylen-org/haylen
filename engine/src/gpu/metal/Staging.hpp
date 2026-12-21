#pragma once

#import <Metal/Metal.h>

#include <cstddef>

#include "gpu/MappedReadback.hpp"

namespace haylen::gpu::metal {

// A copy into a buffer in shared storage, which a blit of its own command buffer makes after the frames committed before it, and which maps once that command buffer completed. The device records the copy into the blit encoder and submits it once.
class Staging final : public MappedReadback::Staging {
  public:
    // Makes the buffer of the size, whose rows lie `pitch` bytes apart, and the command buffer of the copy. Throws `std::runtime_error` when the GPU has no memory for the buffer.
    Staging(id<MTLCommandQueue> queue, std::size_t size, std::size_t pitch);

    [[nodiscard]] id<MTLBlitCommandEncoder> getBlit() const noexcept {
        return blit;
    }

    [[nodiscard]] id<MTLBuffer> getBuffer() const noexcept {
        return buffer;
    }

    // Ends the blit and commits its command buffer.
    void submit();

    [[nodiscard]] Status map(MappedReadback::Mapping& mapping) override;
    void unmap() noexcept override {}

  private:
    id<MTLBuffer> buffer = nil;
    id<MTLCommandBuffer> commands = nil;
    id<MTLBlitCommandEncoder> blit = nil;
    std::size_t rowPitch = 0;
};

} // namespace haylen::gpu::metal
