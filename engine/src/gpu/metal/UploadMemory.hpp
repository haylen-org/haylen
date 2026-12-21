#pragma once

#import <Metal/Metal.h>

#include <cstddef>

#include "gpu/FrameArena.hpp"

namespace haylen::gpu::metal {

// Makes the chunks of a frame arena as buffers in storage that the CPU and the GPU share.
class UploadMemory final {
  public:
    struct Memory {
        id<MTLBuffer> buffer = nil;
    };

    using Arena = FrameArena<UploadMemory>;

    explicit UploadMemory(id<MTLDevice> metal) noexcept : device(metal) {}

    [[nodiscard]] Memory make(std::size_t size);

    void release(Memory& memory) noexcept {
        memory.buffer = nil;
    }

    [[nodiscard]] static std::byte* getData(const Memory& memory) noexcept {
        return static_cast<std::byte*>(memory.buffer.contents);
    }

  private:
    id<MTLDevice> device = nil;
};

} // namespace haylen::gpu::metal
