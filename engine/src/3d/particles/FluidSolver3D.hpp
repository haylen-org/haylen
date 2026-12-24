#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "3d/particles/FluidSettings3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::particles3d {

// The simulation of the particles of a fluid on the CPU, which gives the same particles for the same steps on every machine, and the samples that their surface comes from. The compute programs of the package `fluid3d` do the same with the same numbers.
class FluidSolver3D final {
  public:
    struct Particle {
        math::Vec3 place{};
        math::Vec3 speed{};
    };

    // The samples along each axis for a box of cells: two for each cell, one past each end of the box and the one that ends the last cell.
    [[nodiscard]] static spatial3d::Cell3D countSamples(const spatial3d::Cell3D& cells) noexcept {
        return {cells.x * 2 + 3, cells.y * 2 + 3, cells.z * 2 + 3};
    }

    // The settings of one part of a step of the grid. A particle crosses less than a cell in it, so it stays within the nodes that it reaches.
    [[nodiscard]] static FluidSettings3D dividePart(const FluidSettings3D& settings) noexcept;

    // The place of a particle after it went on at its speed for the seconds, inside the box.
    [[nodiscard]] static math::Vec3 getLedPlace(const FluidSettings3D& settings, const Particle& particle, float lead) noexcept;

    void add(std::span<const Particle> added);
    void clear() noexcept;
    [[nodiscard]] std::span<const Particle> getParticles() const noexcept {
        return particles;
    }

    // Moves the particles by one step whose density constraints keep them apart, as smoothed particles.
    void stepParticles(const FluidSettings3D& settings, core::JobSystem& jobs);

    // Moves the particles by one step through the material point method, which works out the forces on the grid.
    void stepGrid(const FluidSettings3D& settings, core::JobSystem& jobs);

    // Writes the samples of the surface around the particles, below zero inside it, in half cells, with the places led by their speeds for the seconds.
    void sampleSurface(const FluidSettings3D& settings, float lead, core::JobSystem& jobs, std::vector<float>& samples);

  private:
    // The turning and stretching of the speeds around a particle, a row for each axis.
    using Shear = std::array<math::Vec3, 3>;

    struct Node {
        math::Vec3 speed{};
        float mass = 0.0F;
    };

    // The sums of the offsets to the particles near a sample and of their weights.
    struct Splat {
        math::Vec3 offset{};
        float weight = 0.0F;
    };

    // The particles that one job takes.
    static constexpr std::size_t kGrain = 256;

    // The most particles that a row of three cells gives a neighbor, which only a fluid squeezed far past its rest density reaches.
    static constexpr std::uint32_t kMaxRow = 96;

    // The scales of the kernel of the densities and of the slope of the sharper one that pushes, whose reach is one cell, and the density of particles half a cell apart.
    static constexpr float kDensityScale = 1.5666815F;
    static constexpr float kSlopeScale = 14.3239449F;
    static constexpr float kRestDensity = 8.0782F;

    // What keeps a push finite where a particle has almost no neighbors, the longest push of one pass in cells, and the distance within which two particles share a place.
    static constexpr float kSoftness = 0.5F;
    static constexpr float kMaxPush = 0.125F;
    static constexpr float kSamePlace = 1.0e-5F;

    // The cells that sound crosses in a part of a step of the grid, the cells that a particle crosses at most in it, and the most that a place counts as denser than at rest.
    static constexpr float kSoundCells = 0.3F;
    static constexpr float kMaxCells = 0.9F;
    static constexpr float kMaxRatio = 2.0F;

    // The surface in half cells: how far it lies around a particle, the level where the reach of every particle ends, the squared reach of a particle and the weight from which a sample blends in full with its neighbors.
    static constexpr float kSurfaceRadius = 0.9F;
    static constexpr float kOutside = 0.6F;
    static constexpr float kReachSquared = 2.25F;
    static constexpr float kSoftWeight = 1.5F;

    // The weight of one particle at the radius of its surface, and the slope that meets the one of its distance there.
    static constexpr float kLoneWeight = 0.262144F;
    static constexpr float kLoneSlope = 0.267F;

    // The weight under which the middle of the particles fades out, since the whole numbers that the GPU adds no longer tell it.
    static constexpr float kFaintWeight = 0.001F;

    // The layers between two that run at once.
    static constexpr std::size_t kLayerStep = 3;

    [[nodiscard]] static float getLevel(math::Vec3 offset, float weight) noexcept;
    void sortIntoCells(const FluidSettings3D& settings, float lead);
    [[nodiscard]] static std::size_t getCell(const FluidSettings3D& settings, math::Vec3 place) noexcept;
    template <typename Visit> void visitNeighbors(const FluidSettings3D& settings, math::Vec3 place, Visit&& visit) const;
    template <typename Visit> static void visitNodes(const FluidSettings3D& settings, math::Vec3 place, Visit&& visit);
    void visitLayers(const FluidSettings3D& settings, core::JobSystem& jobs, core::FunctionRef<void(std::size_t, std::size_t)> visit) const;

    void solveDensity(const FluidSettings3D& settings, core::JobSystem& jobs);
    void smoothSpeeds(const FluidSettings3D& settings, core::JobSystem& jobs);
    [[nodiscard]] static float getWallShare(const FluidSettings3D& settings, math::Vec3 place) noexcept;
    [[nodiscard]] static math::Vec3 getSlope(math::Vec3 offset, float squared, bool first) noexcept;

    void gatherIntoGrid(const FluidSettings3D& settings, core::JobSystem& jobs);
    void moveGrid(const FluidSettings3D& settings, core::JobSystem& jobs);
    void moveByGrid(const FluidSettings3D& settings, core::JobSystem& jobs);
    [[nodiscard]] static float getShare(float place, int step) noexcept;
    [[nodiscard]] static float getPush(const FluidSettings3D& settings, float density, math::Vec3 place) noexcept;
    [[nodiscard]] static float getFilled(float place, float size) noexcept;
    [[nodiscard]] static math::Vec3 getNodeSpeed(const FluidSettings3D& settings, math::Vec3 place, math::Vec3 speed);
    [[nodiscard]] static math::Vec3 keepOut(math::Vec3 speed, math::Vec3 normal, math::Vec3 surfaceSpeed) noexcept;
    [[nodiscard]] static float keepInside(float near, float far, float speed) noexcept;
    [[nodiscard]] static Shear getCarried(const Shear& shear, float viscosity) noexcept;
    [[nodiscard]] static math::Vec3 turn(const Shear& shear, math::Vec3 offset) noexcept;

    void addSplats(const FluidSettings3D& settings, float lead, core::JobSystem& jobs);
    [[nodiscard]] float getSoftLevel(const spatial3d::Cell3D& counts, const spatial3d::Cell3D& cell) const noexcept;

    // Moves a particle by its speed for the seconds and keeps it out of what it touches.
    static void move(const FluidSettings3D& settings, float seconds, Particle& particle);
    static void collide(const FluidSettings3D& settings, Particle& particle);
    static void touchWalls(const FluidSettings3D& settings, math::Vec3 axis, float low, float high, Particle& particle);
    static void touch(const FluidSettings3D& settings, math::Vec3 normal, float depth, math::Vec3 surfaceSpeed, Particle& particle);

    std::vector<Particle> particles;
    std::vector<Particle> spare;
    std::vector<float> pressures;
    std::vector<std::uint32_t> starts;
    std::vector<std::uint32_t> cellOf;
    std::vector<Shear> shears;
    std::vector<Shear> spareShears;
    std::vector<float> pushes;
    std::vector<Node> nodes;
    std::vector<Splat> splats;
    std::vector<float> levels;
};

} // namespace haylen::particles3d
