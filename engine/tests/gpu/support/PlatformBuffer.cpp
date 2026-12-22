#include "gpu/support/PlatformBuffer.hpp"

#include <stdexcept>

namespace haylen::test {

// The devices of this platform import no buffer of the platform yet, so the tests make none.
class PlatformBuffer::Native final {};

PlatformBuffer::PlatformBuffer(const gpu::Device&, gpu::Device::ExternalFrame::Kind kind, int width, int height, math::Color) : bufferKind(kind), bufferWidth(width), bufferHeight(height) {
    throw std::runtime_error("The GPU tests make no buffer of the platform of this kind on this system.");
}

PlatformBuffer::~PlatformBuffer() = default;

gpu::Device::ExternalFrame PlatformBuffer::makeFrame() {
    return {.kind = bufferKind, .width = bufferWidth, .height = bufferHeight};
}

} // namespace haylen::test
