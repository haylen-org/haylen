#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "2d/graphics/OutlineFront2D.hpp"
#include "2d/graphics/PathTessellation2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Morph2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "math/Triangulator.hpp"

namespace haylen::graphics2d {

class PolygonShape2D;

// The triangles of a polygon shape, kept between draws in the units of its area with the corner of the area as the origin. The shape draws as bands along its outline between edges that lie at a distance from it, whose colors blend from one edge to the next, and the inside of the last edge, so a fill, its border and the fade of both are one mesh without a seam. It keeps a few builds and builds again only the least recently drawn one, in its storage, so a shape that draws again unchanged builds nothing and one that morphs allocates nothing once its storage has grown.
class PolygonTessellation2D final {
  public:
    // An edge of a band at a distance from the outline, outside it for a positive one, in a color.
    struct Edge {
        float distance = 0.0F;
        math::Color color = math::Color::transparent();

        [[nodiscard]] friend bool operator==(const Edge&, const Edge&) = default;
    };

    // The edges of the bands from the outermost one, and whether the inside of the last one fills with its color.
    struct Bands {
        std::array<Edge, 4> edges{};
        std::size_t count = 0;
        bool filled = true;

        void add(float distance, math::Color color) noexcept {
            edges[count++] = {.distance = distance, .color = color};
        }

        [[nodiscard]] friend bool operator==(const Bands&, const Bands&) = default;
    };

    // Returns the triangles of the bands of the shape in an area of the size, where `pixel` is the size of one pixel of the destination in the units of the area. The texture coordinates go from 0 to 1 over the area.
    [[nodiscard]] const PathTessellation2D::Triangles& getBands(const PolygonShape2D& shape, math::Vec2 size, float pixel, const Bands& bands);

    // Returns the triangles of glass, which reach past the outline by the margin and in to the depth. The first texture coordinate of a vertex is its depth inside the outline, and its color holds the normal of the outline there, from 0 to 1 in its first two channels.
    [[nodiscard]] const PathTessellation2D::Triangles& getGlass(const PolygonShape2D& shape, math::Vec2 size, float pixel, float margin, float depth);

    // Returns the points of the outline moved by the distance, clockwise, which last until the next call.
    [[nodiscard]] std::span<const math::Vec2> getOutline(const PolygonShape2D& shape, math::Vec2 size, float pixel, float distance);

    // Returns the curves of the shape in an area of the size at both ends of its morph.
    [[nodiscard]] std::span<const math::Morph2D::Pair> getPairs(const PolygonShape2D& shape, math::Vec2 size);

    // Replaces the outline with the one that a morph shows at its progress in an area of the size.
    void tracePresent(const PolygonShape2D& shape, math::Vec2 size, math::RoundedPolygon2D::Outline& outline);

    // The size of the area that the shape drew in last, or one unit on each side before its first draw.
    [[nodiscard]] math::Vec2 getRecentSize() const noexcept;

    [[nodiscard]] bool contains(const PolygonShape2D& shape, math::Vec2 size, math::Vec2 point);

  private:
    // The curves of a shape stay within this share of a pixel of their lines, and each turns into at most this many.
    static constexpr float kFlatness = 0.25F;
    static constexpr int kMaxSteps = 256;

    // The steps of each curve that a test of a point takes.
    static constexpr int kTouchSteps = 8;

    // The sizes and the builds that a shape keeps.
    static constexpr std::size_t kMorphsKept = 4;
    static constexpr std::size_t kBuildsKept = 6;

    // A corner whose miter reaches farther than this many times its distance from the outline rounds instead, in steps of at most this angle.
    static constexpr float kMiterLimit = 4.0F;
    static constexpr float kRoundStep = 0.35F;

    // Points closer than this share of a pixel are one.
    static constexpr float kLeastStep = 0.01F;

    struct Morph {
        math::Vec2 size{};
        std::uint64_t used = 0;
        math::Morph2D morph;
    };

    struct Build {
        math::Vec2 size{};
        float pixel = 0.0F;
        float progress = 0.0F;
        bool glass = false;
        Bands bands;
        std::uint64_t used = 0;
        PathTessellation2D::Triangles triangles;
    };

    [[nodiscard]] const math::Morph2D& getMorph(const PolygonShape2D& shape, math::Vec2 size);

    // Returns the build that a draw matches, or the least recently drawn one to build again, which `current` tells apart.
    [[nodiscard]] Build& find(const PolygonShape2D& shape, math::Vec2 size, float pixel, bool glass, const Bands& bands, bool& current);

    // Replaces the points and the normals of the edges with those of the outline at the progress of the shape.
    void flatten(const PolygonShape2D& shape, math::Vec2 size, float pixel);
    void addPoint(math::Vec2 point, float least);
    void roundCorners();
    void addCorner(math::Vec2 point, math::Vec2 before, math::Vec2 after);

    // Writes the positions of the points at every edge of the bands into the vertices of the triangles, one run of points for each edge, and joins the runs.
    void buildBands(const Bands& bands, math::Vec2 size, PathTessellation2D::Triangles& triangles);
    void placeEdge(OutlineFront2D& front, const Edge& edge, std::size_t index, math::Vec2 size, PathTessellation2D::Triangles& triangles);
    void fillInside(const OutlineFront2D& front, std::size_t edge, PathTessellation2D::Triangles& triangles);

    std::array<Morph, kMorphsKept> morphs;
    std::array<Build, kBuildsKept> builds;
    std::uint64_t draws = 0;
    math::RoundedPolygon2D::Outline startOutline;
    math::RoundedPolygon2D::Outline finishOutline;

    // The outline as lines before and after its sharp corners round, with the unit normal of the edge that starts at each point.
    std::vector<math::Vec2> flat;
    std::vector<math::Vec2> points;
    std::vector<math::Vec2> normals;

    // The front that moves out, the one that moves in, and the points of the last edge that fill.
    OutlineFront2D outer;
    OutlineFront2D inner;
    std::vector<std::uint32_t> corners;
    std::vector<math::Vec2> moved;
    math::Triangulator triangulator;
};

} // namespace haylen::graphics2d
