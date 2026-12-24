#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::particles3d {

// Ribbons through lines of points in one dynamic mesh for the surface shader `trail3d`, which turns each point across its line toward the camera, unless the ribbon lies across an alignment. The mesh holds room for its ribbons from the start and every write reuses it, so ribbons that change in every frame allocate nothing. The points come from the CPU, or a compute program writes the vertices.
class RibbonMesh3D final {
  public:
    // Who writes the vertices of the mesh: the points that `add` takes, or a compute program, which writes two vertices for each point of each ribbon into the vertex buffer of the mesh.
    enum class Writer : std::uint8_t {
        Cpu,
        Gpu,
    };

    // A point of a ribbon with its width in meters, its color in sRGB and its place along the texture.
    struct Point {
        math::Vec3 position{};
        float width = 0.0F;
        math::Color color{};
        float along = 0.0F;
    };

    // The points that a ribbon of several lines takes at most for each point of its lines, since every line has at least two points and an end of a line takes two more.
    static constexpr std::size_t kRoomPerPoint = 2;

    // Makes room for ribbons of up to as many points each, which must be at least two.
    void reserve(graphics::Device& device, std::size_t ribbons, std::size_t points, Writer writer = Writer::Cpu);

    // Starts to write the ribbons again, each one as its points between `start` and the next `start` or `upload`.
    void clear() noexcept;
    void start(std::optional<math::Vec3> alignment = {}) noexcept;
    void add(const Point& point);

    // Ends the line of points inside the ribbon, so the next point starts another one and nothing draws between the two.
    void endLine();
    void upload(graphics::Device& device);

    // Shows the first ribbons as a compute program of the frame writes them, inside the box, or none.
    void showWritten(std::size_t ribbons, const math::Box3D& bounds);

    [[nodiscard]] const graphics3d::Mesh3D& getMesh() const noexcept {
        return mesh;
    }

    // Whether the last write shows any ribbon.
    [[nodiscard]] bool isEmpty() const noexcept {
        return empty;
    }

  private:
    // Turns the points of the last line along it, or drops a line of a single point.
    void finish();

    // Repeats the last point of the last ribbon up to the points of a ribbon, so its segments past the end have no area.
    void fill();
    [[nodiscard]] math::Vec3 getDirection(std::size_t point) const noexcept;
    void resize(std::size_t vertices);
    void copyVertex(std::size_t from, std::size_t to) noexcept;

    graphics3d::Mesh3D mesh;
    graphics3d::MeshData3D data;
    math::Box3D box{};
    std::optional<math::Vec3> across;
    std::size_t ribbonCount = 0;
    std::size_t pointCount = 0;
    Writer madeFor = Writer::Cpu;

    // The first point of the ribbon that is being written, the first one of its last line and the points written so far.
    std::size_t begin = 0;
    std::size_t first = 0;
    std::size_t written = 0;
    bool empty = true;
};

} // namespace haylen::particles3d
