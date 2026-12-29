#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "2d/graphics/GpuVertex2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class PolygonMesh2D;
class StrokeBuilder2D;

// The triangles of the fill and the stroke of a path, kept between draws in the units of the path. It keeps a few builds of each, one for every fill rule and step of the size of a pixel that the fill draws with and one for every size of a pixel and look that the stroke draws with, and builds again only the least recently drawn one when a draw matches none. A fill keeps its triangles over a whole step, a quarter of an octave, and only moves their edges to the size of the pixel, so a camera that zooms resolves the outlines of a path once in each step. So a path that draws again unchanged copies its triangles and allocates nothing, also when it draws at several scales, by both rules or with several strokes in every frame. A build reuses the storage of the build it replaces, so a path whose shape changes every frame allocates nothing either once that storage has grown, as long as its outlines neither cross nor touch and the bounds of no two of them meet. The vertices are white with the coverage of their point in their alpha, and the fill spans the texture coordinates over the bounds of the path, so a draw only tints and places them.
class PathTessellation2D final {
  public:
    struct Triangles {
        std::vector<GpuVertex2D> vertices;
        std::vector<std::uint32_t> indices;
    };

    // Returns the fill by the rule, where `pixel` is the size of one pixel of the destination in the units of the path. The outlines resolve into simple outlines and holes by the rule first, so crossings and overlaps fill as the rule says.
    [[nodiscard]] const Triangles& getFill(const Path2D& path, math::Polygon2D::FillRule rule, float pixel, PolygonMesh2D& polygons);

    // Returns the stroke of every outline of the path, closed where the path closes it, built with the look of the stroke and the size of its texture in pixels. Throws `std::invalid_argument` for a stroke with widths or colors for each point, which a path does not have, or a stroke whose values cannot draw.
    [[nodiscard]] const Triangles& getStroke(const Path2D& path, const Stroke2D& stroke, float pixel, math::Vec2 textureSize, StrokeBuilder2D& strokes);

    // How many fills and strokes were built, which stays the same while the draws of the path find their triangles kept.
    [[nodiscard]] std::uint64_t getBuildCount() const noexcept {
        return builds;
    }

  private:
    // The curves of a path stay within this share of a pixel of their lines.
    static constexpr float kFlatness = 0.25F;

    // The steps of the size of a pixel in each octave, whose finest size flattens and resolves the outlines of a fill.
    static constexpr float kStepsPerOctave = 4.0F;

    // The builds of the fill and of the stroke that a path keeps.
    static constexpr std::size_t kBuildsKept = 4;

    // The fill resolves its outlines on a grid of this many steps per pixel, and no coordinate of the grid passes the limit.
    static constexpr double kGridSteps = 64.0;
    static constexpr double kGridLimit = 1.0e15;

    // What a fill or a stroke was built from: the revision of the commands, the size of a pixel and the outlines flattened for it, with the draw that used it last.
    struct Build {
        std::uint64_t revision = 0;
        float pixel = 0.0F;
        std::uint64_t used = 0;
        Path2D::Outlines outlines;
        Triangles triangles;
    };

    // The look of the stroke the triangles were built for.
    struct StrokeLook {
        float width = 0.0F;
        Stroke2D::Join join = Stroke2D::Join::Miter;
        Stroke2D::Cap cap = Stroke2D::Cap::Butt;
        float miterLimit = 0.0F;
        Stroke2D::TextureMode textureMode = Stroke2D::TextureMode::Stretch;
        float textureLength = 0.0F;
        math::Vec2 textureSize{};
        float dashOffset = 0.0F;
        std::vector<float> dashes;
    };

    // A point of the outlines of a fill, with the way that its inner vertex goes back and its outer one goes out for each unit of the size of a pixel.
    struct EdgePoint {
        math::Vec2 place;
        math::Vec2 offset;
    };

    struct FillBuild {
        Build build;
        math::Polygon2D::FillRule rule = math::Polygon2D::FillRule::NonZero;
        int step = 0;
        math::Rect2D bounds;
        std::vector<EdgePoint> edge;
    };

    struct StrokeBuild {
        Build build;
        StrokeLook look;
    };

    // The box of an edge of an outline, or of a whole outline, with the place of the point that starts it.
    struct Box {
        float left = 0.0F;
        float right = 0.0F;
        float top = 0.0F;
        float bottom = 0.0F;
        std::uint32_t point = 0;
    };

    // Takes a new revision when the commands of the path differ from the commands it keeps, which makes every build of an older revision stale.
    void update(const Path2D& path);
    [[nodiscard]] bool isCurrent(const Build& build, float pixel) const noexcept;
    void buildFill(FillBuild& fill, float pixel, PolygonMesh2D& polygons);

    // Moves the vertices of a fill to the edges of a size of a pixel of its step.
    static void placeEdges(FillBuild& fill, float pixel) noexcept;
    void resolveOutlines(const Path2D::Outlines& outlines, math::Polygon2D::FillRule rule, double scale);
    [[nodiscard]] bool isSimple(const Path2D::Outlines& outlines);
    [[nodiscard]] bool crossesItself(std::span<const math::Vec2> outline);
    [[nodiscard]] bool anyMeet(std::span<const math::Vec2> outline);
    [[nodiscard]] static bool touch(math::Vec2 a, math::Vec2 b, math::Vec2 c, math::Vec2 d) noexcept;
    [[nodiscard]] static bool foldsBack(math::Vec2 before, math::Vec2 corner, math::Vec2 after) noexcept;
    [[nodiscard]] static double orient(math::Vec2 a, math::Vec2 b, math::Vec2 c) noexcept;
    [[nodiscard]] static bool isWithin(math::Vec2 a, math::Vec2 b, math::Vec2 point) noexcept;
    void buildStroke(StrokeBuild& stroke, const Stroke2D& value, float pixel, math::Vec2 textureSize, StrokeBuilder2D& strokes);
    [[nodiscard]] static bool isLook(const StrokeLook& look, const Stroke2D& stroke, math::Vec2 textureSize) noexcept;

    std::vector<Path2D::Verb> verbs;
    std::vector<math::Vec2> points;
    std::vector<Path2D::Arc> arcs;
    std::uint64_t revision = 0;
    std::uint64_t draws = 0;
    std::uint64_t builds = 0;

    std::array<FillBuild, kBuildsKept> fillBuilds;
    std::vector<math::Vec2> simplePoints;
    std::vector<std::uint32_t> simpleCounts;
    std::vector<Box> boxes;

    std::array<StrokeBuild, kBuildsKept> strokeBuilds;
};

} // namespace haylen::graphics2d
