#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MarchingMesh3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
template <typename T> class TypeBuilder;
} // namespace haylen::core

namespace haylen::particles3d {

class FluidSolver3D;
class GpuFluid3D;
class ParticleKit3D;
struct FluidSettings3D;

// A liquid of particles in a box, for the eyes alone: it flows around the walls of the box, a distance field and moving balls, and pushes none of them. Its surface is a mesh that takes a new shape in every update and draws with any material, such as glass, water or lava. The compute programs of the particles plugin move the particles and build the surface on a device that runs them, where the CPU never reads them, and the task pool does the same everywhere else. Places are in meters in the space of the mesh. `Particles3DPlugin::makeFluid` makes it.
class Fluid3D final : public std::enable_shared_from_this<Fluid3D> {
  public:
    // How the particles push each other. `Sph`, smoothed particle hydrodynamics, keeps the distances between neighbors, which splashes into fine drops. `Mpm`, the material point method, works out the forces on a grid, which costs less for each particle and flows as one body, with waves that carry far.
    enum class Method : std::uint8_t {
        Sph,
        Mpm,
    };

    struct Options {
        math::Box3D box{.min = {-1.0F, 0.0F, -1.0F}, .max = {1.0F, 1.0F, 1.0F}};

        // The radius of a particle. Particles at rest lie two radii apart, and the surface shows waves and drops from about that size on.
        float radius = 0.025F;
        Method method = Method::Sph;
        EmitterConfig3D::Simulation simulation = EmitterConfig3D::Simulation::Gpu;

        // The passes over the distances of the particles in a step with `Sph`, or the parts of a step with `Mpm`. More of them compress the liquid less and cost more.
        int iterations = 4;

        // The share of the differences between the speeds of neighbors that a step evens out, from 0 for water to 1 for honey.
        float viscosity = 0.02F;

        // The share of its speed along a surface that a particle loses in a step that touches it, and the share of the speed into the surface that it bounces back with.
        float friction = 0.0F;
        float restitution = 0.0F;
        math::Vec3 gravity{0.0F, -math::Math::kStandardGravity, 0.0F};

        // The fastest speed of a particle in meters per second.
        float maxSpeed = 20.0F;
        std::size_t maxParticles = 65536;

        // The most triangles of the surface, as `graphics3d::MarchingMesh3D` takes them.
        std::optional<std::size_t> maxTriangles{};
    };

    // A ball that the liquid flows around, whose velocity carries it along.
    struct Obstacle {
        math::Vec3 position{};
        float radius = 0.25F;
        math::Vec3 velocity{};
    };

    static constexpr std::size_t kMaxParticles = std::size_t{1} << 20;
    static constexpr std::size_t kMaxObstacles = 16;
    static constexpr int kMaxIterations = 16;

    // The most cells of the grid, whose sides are four radii long.
    static constexpr std::size_t kMaxCells = std::size_t{1} << 18;

    // The seconds of a step, and the most steps of one update, past which a slow frame slows the liquid down.
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kMaxSteps = 4;

    static void describe(core::TypeBuilder<Fluid3D>& type);

    // The jobs outlive the fluid. Throws `std::invalid_argument` for options out of their ranges, which the sentence names.
    Fluid3D(const Options& settings, core::JobSystem& workers, std::shared_ptr<ParticleKit3D> sharedKit);
    ~Fluid3D();

    Fluid3D(const Fluid3D&) = delete;
    Fluid3D& operator=(const Fluid3D&) = delete;

    // Adds a particle, which the box takes in, and returns `false` when the fluid is full. Throws `std::invalid_argument` for a number that is not finite.
    bool spawn(math::Vec3 position, math::Vec3 velocity = {});

    // Fills the part of the area inside the box with particles at rest distance and returns how many it added.
    std::size_t fill(const math::Box3D& area, math::Vec3 velocity = {});
    void clear();

    // Moves the liquid in steps of `kStep` and shows its surface where the particles stand between two steps. The liquid waits while its programs compile. Throws `std::invalid_argument` for a time that is negative or not finite and `std::logic_error` once the frame renders.
    void update(float deltaSeconds);

    // The balls that the liquid flows around from the next update on, which stand where they are until others take their place. Throws `std::invalid_argument` for more than `kMaxObstacles`, a radius that is not above zero or a number that is not finite.
    void setObstacles(std::span<const Obstacle> value);

    // The solid that the liquid flows around, such as the inside of a bowl, or none without a field. Throws `std::invalid_argument` for a position that is not finite.
    void setCollisionField(const PlacedDistanceField3D& field);

    // Throws `std::invalid_argument` for a number that is not finite.
    void setGravity(math::Vec3 value);
    [[nodiscard]] math::Vec3 getGravity() const noexcept {
        return options.gravity;
    }

    // Throws `std::invalid_argument` for a share outside 0 to 1.
    void setViscosity(float value);
    [[nodiscard]] float getViscosity() const noexcept {
        return options.viscosity;
    }

    // The mesh of the surface, whose every handle shows each update. Its colors are white and it has no texture coordinates.
    [[nodiscard]] const graphics3d::Mesh3D& getMesh() const noexcept {
        return mesh->getMesh();
    }

    // Writes where the particles stand in the surface that the last update showed, three floats each, and returns how many fit. Their order changes from one update to the next. Throws `graphics::UnsupportedError` for a fluid that moves on the GPU, whose particles the CPU never reads.
    std::size_t readPositions(std::span<float> values) const;

    // The particles, none of which leaves before a clear.
    [[nodiscard]] std::size_t getCount() const noexcept {
        return count;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Where the particles move, which is the CPU also for a fluid that asks for the GPU on a device without its programs.
    [[nodiscard]] EmitterConfig3D::Simulation getSimulation() const noexcept;

  private:
    class Samples;

    // The radii of a particle along the side of a cell.
    static constexpr float kCellRadii = 4.0F;

    // The slack of the count of cells, so a box of whole cells takes no more for a rounding.
    static constexpr float kCellSlack = 1.0e-3F;

    static void check(const Options& settings);
    static void checkShare(float value, std::string_view name);
    static void checkFinite(math::Vec3 value, std::string_view name);
    [[nodiscard]] static spatial3d::Cell3D findCells(const Options& settings) noexcept;
    [[nodiscard]] graphics3d::MarchingMesh3D::Options describeSurface() const;

    // The settings of a step in cells of the grid.
    [[nodiscard]] FluidSettings3D describeStep() const;
    void makeSimulation();
    void showSurface(const FluidSettings3D& step, float lead);

    Options options;
    core::JobSystem& jobs;
    std::shared_ptr<ParticleKit3D> kit;
    spatial3d::Cell3D cells{};
    std::unique_ptr<graphics3d::MarchingMesh3D> mesh;

    // The simulation, one of the two.
    std::unique_ptr<FluidSolver3D> solver;
    std::unique_ptr<GpuFluid3D> gpu;
    PlacedDistanceField3D solid;
    std::vector<Obstacle> placed;
    std::size_t count = 0;
    float pending = 0.0F;

    // The surface of the CPU, whose memory the next update takes again.
    std::vector<float> samples;
    std::vector<procedural3d::Geometry3D> slabs;
    procedural3d::Geometry3D geometry;

    // The restores of the device end with the fluid.
    core::LifetimeSource lifetime;
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::Fluid3D::Method> : EnumTable<haylen::particles3d::Fluid3D::Method> {
    static constexpr std::array<Entry, 2> kNames{{{"sph", Value::Sph}, {"mpm", Value::Mpm}}};
};

} // namespace haylen::core
