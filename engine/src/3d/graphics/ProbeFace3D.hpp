#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::graphics3d {

// A face of a capture that a frame draws for a reflection probe or for a grid of light probes: a view of a right angle from a place of a world along an axis, into an image of the light.
struct ProbeFace3D {
    static constexpr std::size_t kFaces = 6;

    // Who takes the face, and the index that its owner names it by, whose remainder by 6 is the face in the order of a cube.
    struct Slot {
        enum class Owner : std::uint8_t {
            ReflectionProbe,
            LightProbeGrid,
        };

        Owner owner = Owner::ReflectionProbe;
        std::size_t index = 0;
    };

    Slot slot{};
    std::shared_ptr<RenderWorld3D> world{};

    // The place of the capture in the world, away from its origin.
    math::DVec3 place{};
    graphics::RenderTarget target{};
    float nearPlane = 0.0F;
    float farPlane = 0.0F;
    std::uint32_t layers = 0;
    math::Color clearColor{};
};

} // namespace haylen::graphics3d
