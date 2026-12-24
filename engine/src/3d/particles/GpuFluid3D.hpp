#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>

#include "3d/particles/FluidSettings3D.hpp"
#include "3d/particles/FluidSolver3D.hpp"
#include "haylen/3d/graphics/MarchingMesh3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::particles3d {

class GpuSimulation3D;

// The particles of a fluid on the GPU, which the compute programs of the package `fluid3d` move and cover with a surface as `FluidSolver3D` does on the CPU.
class GpuFluid3D final {
  public:
    // The programs of the package, in its order.
    enum class Program : std::uint8_t {
        Add,
        Predict,
        Gather,
        Density,
        Solve,
        Smooth,
        Clear,
        Splat,
        Press,
        Slow,
        Advance,
        Cover,
        Level,
        Soften,
        Count,
        Surface,
    };

    // Whether the grid moves the particles, as `FluidSolver3D::stepGrid` does, in a box of the cells.
    GpuFluid3D(GpuSimulation3D& simulation, bool onGrid, std::size_t capacity, const spatial3d::Cell3D& cells);

    GpuFluid3D(const GpuFluid3D&) = delete;
    GpuFluid3D& operator=(const GpuFluid3D&) = delete;

    // Whether the programs compiled, with those of the sort and the scan. An answer of `false` marks the frame as incomplete.
    [[nodiscard]] bool isReady();

    // Adds particles, which reach the GPU with the next step or surface.
    void add(std::span<const FluidSolver3D::Particle> particles);
    void clear() noexcept;

    void step(const FluidSettings3D& settings);
    void showSurface(const FluidSettings3D& settings, float lead, graphics3d::MarchingMesh3D& mesh);

  private:
    // The uniform block `fluid3d_step`.
    struct Step {
        std::array<std::int32_t, 4> cells{};
        math::Vec4 size{};
        math::Vec4 origin{};
        math::Vec4 gravity{};
        math::Vec4 shares{};
        std::array<std::int32_t, 4> counts{};
        std::array<math::Vec4, Fluid3D::kMaxObstacles> obstacles{};
        std::array<math::Vec4, Fluid3D::kMaxObstacles> obstacleSpeeds{};
    };

    static constexpr int kGroup = 128;
    static constexpr int kSampleGroup = 4;

    // The floats of a particle: its place and its speed, and with a grid the nine of its shear.
    static constexpr int kFloats = 6;
    static constexpr int kGridFloats = 15;

    // The words of a node of the grid and of the sums at a sample.
    static constexpr std::size_t kEntryWords = 4;

    [[nodiscard]] graphics::Buffer make(std::size_t words, std::string_view label);
    [[nodiscard]] Step describe(const FluidSettings3D& settings) const;
    [[nodiscard]] graphics::ComputePrograms::Named writeStep(const Step& step);

    // The step for the program that clears the entries.
    [[nodiscard]] graphics::ComputePrograms::Named writeClear(Step step, std::size_t entries);
    [[nodiscard]] graphics::ComputePrograms::Named getParticles() const;
    [[nodiscard]] graphics::ComputePrograms::Named getMoved() const;
    void dispatch(Program program, std::initializer_list<graphics::ComputePrograms::Named> named, std::size_t invocations);

    // Puts the particles that came since the last call after the others.
    void takeAdded(const FluidSettings3D& settings);
    void stepParticles(const FluidSettings3D& settings);
    void stepGrid(const FluidSettings3D& settings);

    GpuSimulation3D& gpu;
    graphics::ComputePrograms& programs;
    bool grid = false;
    std::size_t nodeCount = 0;
    std::size_t sampleCount = 0;

    // The particles before and after a pass over their neighbors, which change places. A fluid on a grid moves its particles in place.
    graphics::Buffer particles;
    graphics::Buffer moved;
    graphics::Buffer keys;
    graphics::Buffer order;
    graphics::Buffer starts;
    graphics::Buffer pressures;
    graphics::Buffer nodes;
    graphics::Buffer splats;
    graphics::Buffer levels;

    // The particles on the GPU, and those that wait to go there.
    std::size_t count = 0;
    std::vector<FluidSolver3D::Particle> added;
    graphics::ComputePrograms::Words addedWords;
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::GpuFluid3D::Program> : EnumTable<haylen::particles3d::GpuFluid3D::Program> {
    static constexpr std::array<Entry, 16> kNames{{{"add", Value::Add}, {"predict", Value::Predict}, {"gather", Value::Gather}, {"density", Value::Density}, {"solve", Value::Solve}, {"smooth", Value::Smooth}, {"clear", Value::Clear}, {"splat", Value::Splat}, {"press", Value::Press}, {"slow", Value::Slow}, {"advance", Value::Advance}, {"cover", Value::Cover}, {"level", Value::Level}, {"soften", Value::Soften}, {"count", Value::Count}, {"surface", Value::Surface}}};
};

} // namespace haylen::core
