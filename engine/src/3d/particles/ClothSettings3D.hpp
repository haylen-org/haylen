#pragma once

#include <limits>
#include <optional>
#include <span>

#include "haylen/3d/particles/Cloth3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// What moves the points of a cloth in one part of a step, in meters and seconds, which the CPU and the compute programs of the package `cloth3d` read alike.
struct ClothSettings3D {
    float seconds = 0.0F;

    // Where the pinned points stand at the end of the part, and whether they hold the cloth.
    math::Vec3 position{};
    math::Quat rotation{};
    bool held = true;

    math::Vec3 gravity{};

    // The wind, the share of its strength that its gusts add and take, their speeds to its side and up across it, how far they went, in radians, and the push of the air for each meter.
    math::Vec3 wind{};
    float gusts = 0.0F;
    math::Vec3 gustSide{};
    math::Vec3 gustUp{};

    // Points along the wind and counts radians for each meter.
    math::Vec3 gustAlong{};
    float gustPhase = 0.0F;
    float drag = 0.0F;

    // The share of the speed that a part takes away, the share of the way to its length that a pass moves a side and a fold, and the friction of what the cloth touches.
    float damping = 0.0F;
    float stiffness = 1.0F;
    float foldStiffness = 0.0F;
    float friction = 0.0F;
    float maxSpeed = 0.0F;
    int passes = 1;

    // The distance that parts of the cloth which lie apart in the mesh keep from each other, 0 for a cloth that passes through itself.
    float selfDistance = 0.0F;

    // What the cloth stays out of, from which its points keep the distance of the thickness, and the box it stays in, without one endless.
    float thickness = 0.0F;
    std::span<const Cloth3D::Obstacle> obstacles{};
    PlacedDistanceField3D solid{};
    math::Box3D box{.min = {-kEndless, -kEndless, -kEndless}, .max = {kEndless, kEndless, kEndless}};

    static constexpr float kEndless = 1.0e30F;
};

} // namespace haylen::particles3d
