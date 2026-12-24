#pragma once

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The images of the shadow maps that the fog, the casters and the surfaces read: the atlas with the sampler that compares its depths, and the texel that stands in for it in a frame without one.
struct ShadowImages3D {
    graphics::Texture shadowAtlas;
    graphics::GpuObject<gpu::Device::Sampler> shadowSampler;
    graphics::GpuObject<gpu::Device::Image> shadowStandIn;
};

} // namespace haylen::graphics3d
