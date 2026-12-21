#include "gpu/metal/UploadMemory.hpp"

#include <format>
#include <stdexcept>

namespace haylen::gpu::metal {

// The CPU caches the buffer, since small writes into write-combined memory cost more.
UploadMemory::Memory UploadMemory::make(std::size_t size) {
    id<MTLBuffer> buffer = [device newBufferWithLength:size options:MTLResourceStorageModeShared];
    if (buffer == nil) {
        throw std::runtime_error(std::format("The GPU has no memory for the {} bytes that a frame uploads.", size));
    }

    buffer.label = @"haylen-upload";
    return {.buffer = buffer};
}

} // namespace haylen::gpu::metal
