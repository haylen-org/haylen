#pragma once

#include "haylen/gpu/Device.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// The range and the direction of depth that the 3D renderer draws with on a GPU device. Depth is reversed in a buffer of floats wherever clip space runs from 0 to 1, which keeps far surfaces apart, and runs from the near plane to the far plane where clip space runs from -1 to 1, as on OpenGL, OpenGL ES and WebGL2 without clip control, since a reversed range gains no precision there.
struct DepthConvention3D {
    math::Mat4::DepthRange depthRange = math::Mat4::DepthRange::ZeroToOne;
    bool reversedDepth = true;

    [[nodiscard]] static constexpr DepthConvention3D of(const gpu::Device::Capabilities& capabilities) noexcept {
        return {capabilities.depthRange, capabilities.depthRange == math::Mat4::DepthRange::ZeroToOne};
    }
};

} // namespace haylen::graphics3d
