#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The mesh of a surface that marching cubes find again as often as every frame between samples in a box of cells, such as the one of metaballs or of a fluid. On a device with compute the programs of the owner write the samples and walk the cells through the blocks of `haylen/3d/marching3d.glsl`, and the mesh draws as many triangles as they counted without a read by the CPU. Everywhere else, and until the programs compiled, `show` takes a surface that the CPU built.
class MarchingMesh3D final {
  public:
    using Cells = procedural3d::DistanceField3D::Cells;

    struct Options {
        // What the log calls the surface, such as "metaballs", which also names the buffers.
        std::string name{};

        // The cells of the box, its smallest corner, the length of a cell in meters and the box that holds every vertex.
        spatial3d::Cell3D cells{};
        math::Vec3 origin{};
        float spacing = 1.0F;
        math::Box3D bounds{};

        // The most triangles that the mesh holds, as many as a closed surface along the sides of the box takes without the option, past which the last triangles stay out and the log says so once.
        std::optional<std::size_t> maxTriangles{};

        // Whether compute programs write the vertices, on a device where `runs` tells that they do.
        bool compute = true;
    };

    // The samples that the programs of the owner write: the cells that hold the surface, the count of what makes it and the values that the program of the samples takes, which the blocks read as `grid_counts.x` and `grid_levels`.
    struct Field {
        Cells cells{};
        int sources = 0;
        math::Vec4 levels{};
    };

    // The most triangles that `maxTriangles` asks for.
    static constexpr std::size_t kMaxTriangles = std::size_t{1} << 20;

    // The most resources that the program of the vertices reads besides those of the mesh.
    static constexpr std::size_t kMaxOthers = 4;

    // The services outlive the mesh. Throws `std::invalid_argument` for a count of triangles outside 1 to `kMaxTriangles`.
    MarchingMesh3D(graphics::Device& device, graphics::FrameComposer& composer, const Options& options);

    MarchingMesh3D(const MarchingMesh3D&) = delete;
    MarchingMesh3D& operator=(const MarchingMesh3D&) = delete;

    // Whether the buffers and the dispatches of a mesh with these options fit the device, which also needs the algorithms of `graphics::GpuAlgorithms`.
    [[nodiscard]] static bool runs(const gpu::Device::Capabilities& capabilities, const Options& options);

    // The mesh, whose every handle shows each update.
    [[nodiscard]] const Mesh3D& getMesh() const noexcept {
        return mesh;
    }
    [[nodiscard]] std::size_t getMaxTriangles() const noexcept {
        return maxTriangles;
    }

    // Whether the mesh draws what programs wrote, which goes with a lost device, so the owner writes it again.
    [[nodiscard]] bool isMarched() const noexcept {
        return !mesh.getDrawRange();
    }

    // Draws no surface until the next one.
    void clear();

    // Whether the algorithms that the walk needs compiled, which the first call starts.
    [[nodiscard]] bool isReady() const;

    // Gives the dispatches that follow the grid of the samples. The program of the samples reads it as `marching3d_grid` and writes one float for each corner of the cells into `marching3d_samples`.
    void prepare(const Field& field);
    [[nodiscard]] graphics::ComputePrograms::Named getGrid() const noexcept {
        return {.name = "marching3d_grid", .resource = {.buffer = grid}};
    }
    [[nodiscard]] graphics::ComputePrograms::Named getSamples() const noexcept {
        return {.name = "marching3d_samples", .resource = {.buffer = samples}};
    }

    // Walks the cells of the samples with the programs of the owner that hold the blocks `marching3d_count` and `marching3d_surface`, whose second also reads the other resources by the names of their bindings, at most `kMaxOthers` of them.
    void march(graphics::ComputePrograms& programs, std::size_t countProgram, std::size_t surfaceProgram, std::span<const graphics::ComputePrograms::Named> others);

    // Draws a surface that the CPU built, whose memory the mesh may swap with its own, inside the cells.
    void show(procedural3d::Geometry3D& geometry, const Cells& cells);

  private:
    // The uniform block `marching3d_grid`.
    struct Grid {
        std::array<std::int32_t, 4> counts{};
        std::array<std::int32_t, 4> first{};
        std::array<std::int32_t, 4> cells{};
        std::array<std::int32_t, 4> box{};
        math::Vec4 origin{};
        math::Vec4 levels{};
    };

    // The resources of the walk itself.
    static constexpr std::size_t kResources = 6;

    static constexpr int kCountGroup = 4;
    static constexpr int kSurfaceGroup = 64;

    // The floats of a vertex, which the programs write as the mesh lays them: a position, a normal and a color.
    static constexpr std::size_t kVertexFloats = 10;

    // The words of a case, 8 edges in each one, whose last byte counts its triangles, since a case takes 30 edges at most.
    static constexpr std::size_t kCaseWords = 4;

    // The most triangles that marching cubes put into one cell.
    static constexpr std::size_t kCellTriangles = 5;

    [[nodiscard]] static std::size_t chooseTriangles(const Options& options);
    [[nodiscard]] static std::size_t countCells(const spatial3d::Cell3D& cells) noexcept;
    [[nodiscard]] static std::size_t countSamples(const spatial3d::Cell3D& cells) noexcept;
    [[nodiscard]] static std::vector<std::uint32_t> packCases();
    [[nodiscard]] Mesh3D makeMesh() const;
    void makeBuffers();
    [[nodiscard]] math::Box3D getBounds(const Cells& cells) const noexcept;

    // Reads how many triangles the surface took, one read at a time and only until the log told once that some stayed out. The draws never wait for it.
    void watchCount();
    void writeCorners(const procedural3d::Geometry3D& geometry, std::size_t count);
    void warnOf(std::size_t made);

    graphics::Device& device;
    graphics::FrameComposer& composer;
    Options options;
    std::size_t maxTriangles = 0;
    Mesh3D mesh;
    graphics::Buffer grid;
    graphics::Buffer samples;
    graphics::Buffer cases;
    graphics::Buffer places;
    Grid block;

    // The vertices of the CPU, whose memory the next surface takes again.
    MeshData3D data;
    bool warned = false;
    bool watching = false;

    // The reads of the device end with the mesh.
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
