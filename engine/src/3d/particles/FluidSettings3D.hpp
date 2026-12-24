#pragma once

#include <span>

#include "haylen/3d/particles/Fluid3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// What moves the particles of a fluid in one step, in cells of its grid and seconds, which the CPU and the compute programs of the package `fluid3d` read alike. A particle has a radius of a quarter of a cell, and particles at rest lie half a cell apart, so a cell holds eight of them.
struct FluidSettings3D {
    static constexpr float kRadius = 0.25F;
    static constexpr float kRestDistance = 0.5F;
    static constexpr float kRestCount = 8.0F;

    // The cells that hold the box and the size of the box, whose last cells it may fill in part.
    spatial3d::Cell3D cells{};
    math::Vec3 size{};

    // The smallest corner of the box and the length of a cell in meters, which place the solid of the distance field.
    math::Vec3 origin{};
    float spacing = 1.0F;
    PlacedDistanceField3D solid{};
    std::span<const Fluid3D::Obstacle> obstacles{};

    math::Vec3 gravity{};
    float seconds = 0.0F;

    // The share of the differences between the speeds of neighbors that a step, or a part of one on a grid, takes away, the share of the speed along a surface that a touch takes away, and the share of the speed into a surface that it gives back.
    float viscosity = 0.0F;
    float friction = 0.0F;
    float restitution = 0.0F;
    float maxSpeed = 0.0F;

    // The passes that push compressed particles apart, or the parts of a step that a grid of forces takes.
    int iterations = 1;
};

} // namespace haylen::particles3d
