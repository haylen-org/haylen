#include "gpu/support/ReadableSurface.hpp"

#include <stdexcept>

namespace haylen::test {

// The platforms without a surface that the tests read back.
class ReadableSurface::Native final {};

ReadableSurface::ReadableSurface(const gpu::Device&, OffscreenSurface&, int, int) {
    throw std::runtime_error("The tests read back the native surfaces of Android and Apple platforms alone.");
}

ReadableSurface::~ReadableSurface() = default;

std::optional<math::Color> ReadableSurface::readMiddle() {
    return std::nullopt;
}

} // namespace haylen::test
