#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/OccluderMesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::graphics3d {

// The occluders that a camera sees, drawn on the CPU into a small image of cells that keeps how near the nearest surface that covers a whole cell is. It never hides what shows: a cell counts for an occluder only where the occluder covers all of it, and keeps the farthest point of the occluder in the cell. The same frame that draws the buffer reads it, so a camera that jumps is right at once. The bands of the buffer draw in parallel on the job system, and a buffer that draws a view of the same size again allocates nothing.
class OcclusionBuffer3D final {
  public:
    // What the camera of the view looks through: the matrix that takes the world into its space, its projection with its range of depth, the layers it sees and the width of its image over its height.
    struct Sight {
        math::Mat4 viewMatrix;
        math::Mat4 projection;
        math::Mat4::DepthRange depthRange = math::Mat4::DepthRange::ZeroToOne;
        std::uint32_t layers = 0xFFFFFFFFU;
        float aspect = 1.0F;
    };

    // The cells of the longer side of the image, and the fewest of the shorter one.
    static constexpr int kCells = 256;
    static constexpr int kMinCells = 16;

    // The most occluders and triangles of occluders that one view draws, those that cover the most of its sight first.
    static constexpr std::size_t kMaxOccluders = 128;
    static constexpr std::size_t kMaxTriangles = 32768;

    void draw(const Sight& sight, std::span<const RenderWorld3D::Occluder> occluders, core::JobSystem& jobs);

    // Whether the occluders hide the whole sphere from the camera, or the sphere lies wholly past the sides of its image. A buffer without occluders hides nothing.
    [[nodiscard]] bool hides(const math::Sphere3D& sphere) const noexcept;

    // The occluders that the last view drew.
    [[nodiscard]] std::size_t getOccluderCount() const noexcept {
        return shapes.size();
    }

  private:
    // The rows of cells that one job draws, two rows of blocks, and the side of a block of cells, whose farthest cell answers for all of them.
    static constexpr int kBandRows = 16;
    static constexpr int kBlockCells = 8;
    static constexpr int kMaxBlocks = kCells / kBlockCells;

    // How far around an outline a cell counts as open, in cells, so the rounding of the outline of the image on the GPU never shows what the buffer hides.
    static constexpr double kOutlineReach = 0.02;

    // How far around a surface a cell counts as touched, in cells, which takes in the rounding of its corners.
    static constexpr double kSurfaceReach = 1e-6;

    // The smallest depth along a camera in perspective that a surface draws at, and the smallest area in cells that gives a surface its slope.
    static constexpr double kMinDepth = 1e-4;
    static constexpr double kMinArea = 1e-9;

    // How much nearer than a sphere a cell must be to hide it, as a share of its nearness, which is above the rounding of both.
    static constexpr float kNearnessMargin = 1e-5F;

    // A triangle keeps its three corners and gains one for each of the three planes that cut it.
    static constexpr std::size_t kMaxPlanes = 3;
    static constexpr std::size_t kMaxCorners = 3 + kMaxPlanes;

    enum class Facing : std::uint8_t {
        None,
        Front,
        Back,
    };

    // A point in the space of the camera, and whether a plane cut the side that starts there.
    struct Corner {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
        bool cut = false;
    };

    // A half of the space of the camera, whose points give zero or more.
    struct HalfSpace {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
        double offset = 0.0;

        [[nodiscard]] double measure(const Corner& corner) const noexcept {
            return x * corner.x + y * corner.y + z * corner.z + offset;
        }
    };

    struct Polygon {
        std::array<Corner, kMaxCorners> corners{};
        std::size_t count = 0;
    };

    // A point of the image in cells, with how near it is.
    struct Cell {
        double x = 0.0;
        double y = 0.0;
        double nearness = 0.0;
    };

    // A part of a triangle in the image: its corners, the rows it reaches, its nearness as a plane over the cells and the farthest and the nearest of its corners.
    struct Surface {
        std::uint32_t firstCorner = 0;
        std::uint32_t cornerCount = 0;
        int firstRow = 0;
        int lastRow = 0;
        double slopeX = 0.0;
        double slopeY = 0.0;
        double offset = 0.0;
        double farthest = 0.0;
        double nearest = 0.0;
    };

    // A side where the triangles of an occluder end in the image.
    struct Outline {
        Cell start;
        Cell end;
    };

    // An occluder of the view: its surfaces, its outlines and the cells it reaches.
    struct Shape {
        std::size_t firstSurface = 0;
        std::size_t surfaceCount = 0;
        std::size_t firstOutline = 0;
        std::size_t outlineCount = 0;
        int firstRow = 0;
        int lastRow = 0;
        int firstColumn = 0;
        int lastColumn = 0;
    };

    struct Candidate {
        float cover = 0.0F;
        std::uint32_t place = 0;
    };

    // The columns that a shape reaches in a row.
    struct Columns {
        int first = 0;
        int last = -1;
    };

    using Band = std::array<float, static_cast<std::size_t>(kBandRows) * kCells>;

    void choose(const Sight& sight, std::span<const RenderWorld3D::Occluder> occluders);
    void addShape(const Sight& sight, const RenderWorld3D::Occluder& occluder);
    void addSurface(const Polygon& polygon);
    void addOutline(const Corner& start, const Corner& end);
    void addHalfSpaces(const Sight& sight);
    void drawBand(int band) noexcept;
    void drawSurface(Band& covered, const Surface& surface, int row) const noexcept;
    void drawOutline(Band& covered, const Outline& outline, const Shape& shape, int row) const noexcept;
    void measureBlocks(int firstRow, int lastRow) noexcept;

    // Cuts away the part of the polygon outside the half space, and marks the side that the cut leaves.
    static void cut(Polygon& polygon, const HalfSpace& half) noexcept;

    // Widens the span of a row by the part of a side that lies in the row.
    static void widen(const Cell& start, const Cell& end, double top, double bottom, double& left, double& right) noexcept;

    [[nodiscard]] Cell project(const Corner& corner) const noexcept;
    [[nodiscard]] Facing getFacing(const Corner& a, const Corner& b, const Corner& c, bool mirrored) const noexcept;
    [[nodiscard]] Columns toColumns(double left, double right, double reach) const noexcept;
    [[nodiscard]] static int toCell(double value, int count) noexcept;

    int columns = kCells;
    int rows = kCells;
    bool perspective = true;
    math::Mat4 view;
    math::Mat4 lens;
    std::array<HalfSpace, kMaxPlanes> halfSpaces{};
    std::size_t halfSpaceCount = 0;
    std::vector<float> cells;
    std::vector<float> blocks;
    std::vector<Candidate> candidates;
    std::vector<Corner> vertices;
    std::vector<Facing> facings;
    std::vector<Shape> shapes;
    std::vector<Surface> surfaces;
    std::vector<Cell> corners;
    std::vector<Outline> outlines;
};

} // namespace haylen::graphics3d
