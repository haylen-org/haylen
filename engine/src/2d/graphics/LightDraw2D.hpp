#pragma once

#include <cstdint>

#include "2d/lighting/ShadowMap2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"

namespace haylen::graphics2d {

// A light of a lit canvas as the light pass draws it, with the row of the shadow map it reads, or -1 without shadows, and where the texels of a directional map lie.
struct LightDraw2D {
    lighting2d::Light2D light;
    int shadowRow = -1;
    lighting2d::ShadowMap2D::Axis axis{};

    // The buffers of the lights that the GPU writes, in the buffer draws of the frame, where the light is the one that every record shares, or none.
    std::int32_t bufferDraw = -1;
};

} // namespace haylen::graphics2d
