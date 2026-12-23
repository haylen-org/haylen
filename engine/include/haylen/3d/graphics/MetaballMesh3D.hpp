#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/Metaballs3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Shaders3D;

// The mesh of balls that melt into each other, which takes the surface of `procedural3d::Metaballs3D` as often as every frame and draws with any material. A device with compute programs builds the surface on the GPU through the package `metaballs3d`, which also counts the triangles that the mesh draws, and the task pool builds it on every other one and until the programs compiled. The mesh takes the surface of its last balls again by itself once another GPU device replaced a lost one.
class MetaballMesh3D final {
  public:
    // The most triangles that the mesh holds, as many as a closed surface along the sides of the box takes without the option, past which the last triangles stay out and the log says so once. Without `compute` the task pool builds the surface on every device, such as for a mesh of a few balls beside a busy GPU.
    struct Options {
        procedural3d::Metaballs3D::Options surface{};
        std::optional<std::size_t> maxTriangles{};
        bool compute = true;
    };

    // The most triangles that `maxTriangles` asks for.
    static constexpr std::size_t kMaxTriangles = std::size_t{1} << 20;

    // The services outlive the mesh. Throws `std::invalid_argument` as `procedural3d::Metaballs3D` does and for a count of triangles outside 1 to `kMaxTriangles`.
    MetaballMesh3D(graphics::Device& device, graphics::FrameComposer& composer, core::JobSystem& jobs, const Shaders3D& shaders, const Options& options);
    ~MetaballMesh3D();

    MetaballMesh3D(const MetaballMesh3D&) = delete;
    MetaballMesh3D& operator=(const MetaballMesh3D&) = delete;

    // The mesh, whose normals and colors come from the balls. Every handle of it shows each update.
    [[nodiscard]] const Mesh3D& getMesh() const noexcept {
        return mesh;
    }
    [[nodiscard]] std::size_t getMaxTriangles() const noexcept {
        return maxTriangles;
    }

    // Whether compute programs build the surface once they compiled in the background, which the first update starts.
    [[nodiscard]] bool isComputed() const noexcept {
        return programs != nullptr;
    }

    // Gives the mesh the surface of the balls before the passes of the frame. Throws `std::invalid_argument` as `Metaballs3D::findCells` does and `std::logic_error` once the frame renders.
    void update(std::span<const procedural3d::Metaballs3D::Ball> balls);

  private:
    struct Programs;

    using Cells = procedural3d::Metaballs3D::Cells;

    // The floats of a vertex, which the programs write as the mesh lays them: a position, a normal and a color.
    static constexpr std::size_t kVertexFloats = 10;

    [[nodiscard]] std::size_t chooseTriangles(const std::optional<std::size_t>& asked) const;
    [[nodiscard]] bool runs(const gpu::Device::Capabilities& capabilities) const noexcept;
    [[nodiscard]] Mesh3D makeMesh(bool computed) const;
    [[nodiscard]] math::Box3D getBounds(const Cells& cells) const noexcept;
    void compute(std::span<const procedural3d::Metaballs3D::Ball> balls, const Cells& cells);
    void dispatch();
    [[nodiscard]] bool isReady() const;
    void build(std::span<const procedural3d::Metaballs3D::Ball> balls);

    // Reads how many triangles the surface took, one read at a time and only until the log told once that some stayed out. The draws never wait for it.
    void watchCount();
    void writeCorners(std::size_t count);
    void warnOf(std::size_t made);

    graphics::Device& device;
    graphics::FrameComposer& composer;
    core::JobSystem& jobs;
    procedural3d::Metaballs3D surface;
    std::size_t maxTriangles = 0;
    std::unique_ptr<Programs> programs;
    Mesh3D mesh;

    // The surface of the task pool, whose memory the next update takes again.
    procedural3d::Geometry3D geometry;
    MeshData3D data;
    bool warned = false;
    bool watching = false;

    // The reads and the restores of the device end with the mesh.
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
