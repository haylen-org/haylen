#include "gpu/metal/Staging.hpp"

#include <format>
#include <span>
#include <stdexcept>

namespace haylen::gpu::metal {

Staging::Staging(id<MTLCommandQueue> queue, std::size_t size, std::size_t pitch) : rowPitch(pitch) {
    buffer = [queue.device newBufferWithLength:size options:MTLResourceStorageModeShared];
    if (buffer == nil) {
        throw std::runtime_error(std::format("The GPU has no memory to read {} bytes back into.", size));
    }

    @autoreleasepool {
        commands = [queue commandBuffer];
        commands.label = @"haylen-readback";
        blit = [commands blitCommandEncoder];
    }
}

void Staging::submit() {
    [blit endEncoding];
    blit = nil;
    @autoreleasepool {
        [commands commit];
    }
}

// A command buffer that the GPU could not run, such as on a lost device, ends with an error instead of completing.
MappedReadback::Staging::Status Staging::map(MappedReadback::Mapping& mapping) {
    const MTLCommandBufferStatus status = commands.status;
    if (status == MTLCommandBufferStatusError) {
        return Status::Failed;
    }

    if (status != MTLCommandBufferStatusCompleted) {
        return Status::Copying;
    }

    mapping = {.bytes = std::span<const std::byte>(static_cast<const std::byte*>(buffer.contents), buffer.length), .rowPitch = rowPitch};
    return Status::Mapped;
}

} // namespace haylen::gpu::metal
