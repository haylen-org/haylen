#include "2d/graphics/PathTessellation2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>

#include "2d/graphics/PolygonMesh2D.hpp"
#include "2d/graphics/StrokeBuilder2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "math/Clipper2.hpp"

namespace haylen::graphics2d {

void PathTessellation2D::update(const Path2D& path) {
    if (revision != 0 && std::ranges::equal(path.getVerbs(), verbs) && std::ranges::equal(path.getPoints(), points) && std::ranges::equal(path.getArcs(), arcs)) {
        return;
    }

    verbs.assign(path.getVerbs().begin(), path.getVerbs().end());
    points.assign(path.getPoints().begin(), path.getPoints().end());
    arcs.assign(path.getArcs().begin(), path.getArcs().end());
    ++revision;
}

bool PathTessellation2D::isCurrent(const Build& build, float pixel) const noexcept {
    return build.revision == revision && build.pixel == pixel;
}

// A draw that matches no build makes the build drawn longest ago again, where a build never made counts as the oldest. The outlines flatten and resolve for the smallest pixel of the step, so no size within it shows a corner of a curve.
const PathTessellation2D::Triangles& PathTessellation2D::getFill(const Path2D& path, math::Polygon2D::FillRule rule, float pixel, PolygonMesh2D& polygons) {
    update(path);
    ++draws;
    const int step = static_cast<int>(std::floor(std::log2(pixel) * kStepsPerOctave + 0.001F));
    FillBuild* chosen = &fillBuilds.front();
    for (FillBuild& kept : fillBuilds) {
        if (kept.build.revision == revision && kept.step == step && kept.rule == rule) {
            kept.build.used = draws;
            placeEdges(kept, pixel);
            return kept.build.triangles;
        }

        if (kept.build.used < chosen->build.used) {
            chosen = &kept;
        }
    }

    ++builds;
    const float finest = std::exp2(static_cast<float>(step) / kStepsPerOctave);
    Build& build = chosen->build;
    build.revision = 0;
    path.flatten(finest * kFlatness, build.outlines);
    chosen->rule = rule;
    chosen->step = step;
    buildFill(*chosen, finest, polygons);
    placeEdges(*chosen, pixel);
    build.revision = revision;
    build.used = draws;
    return build.triangles;
}

// Every outline fills as if it closes. The union of the outlines by the rule gives simple outlines and holes that touch at most at corners, whose edges all fade, on a grid fine enough that its steps never show. Outlines that are simple already fill as they are, since the union would give them back.
void PathTessellation2D::buildFill(FillBuild& fill, float pixel, PolygonMesh2D& polygons) {
    Triangles& triangles = fill.build.triangles;
    const Path2D::Outlines& outlines = fill.build.outlines;
    triangles.vertices.clear();
    triangles.indices.clear();
    fill.edge.clear();

    if (outlines.counts.empty()) {
        return;
    }

    const math::Rect2D bounds = math::Geometry2D::bounds(outlines.points);
    const std::uint32_t white = math::Color::white().toRgba8();
    if (isSimple(outlines)) {
        polygons.build(outlines.points, outlines.counts, white, pixel, {});
    } else {
        const double extent = std::max({std::fabs(static_cast<double>(bounds.getLeft())), std::fabs(static_cast<double>(bounds.getRight())), std::fabs(static_cast<double>(bounds.getTop())), std::fabs(static_cast<double>(bounds.getBottom())), 1.0});
        const double scale = std::min(kGridSteps / static_cast<double>(pixel), kGridLimit / extent);
        resolveOutlines(outlines, fill.rule, scale);
        polygons.build(simplePoints, simpleCounts, white, pixel, {});
    }

    triangles.vertices.assign(polygons.getVertices().begin(), polygons.getVertices().end());
    triangles.indices.assign(polygons.getIndices().begin(), polygons.getIndices().end());

    // The mesh gives every point an inner vertex and then an outer one, as far from it on both sides.
    for (std::size_t index = 0; index + 1 < triangles.vertices.size(); index += 2) {
        const std::array<float, 2>& inner = triangles.vertices[index].position;
        const std::array<float, 2>& outer = triangles.vertices[index + 1].position;
        const math::Vec2 inside{inner[0], inner[1]};
        const math::Vec2 outside{outer[0], outer[1]};
        fill.edge.push_back({.place = (inside + outside) * 0.5F, .offset = (outside - inside) * (0.5F / pixel)});
    }

    fill.bounds = {bounds.x, bounds.y, std::max(bounds.width, 1.0e-6F), std::max(bounds.height, 1.0e-6F)};
    fill.build.pixel = 0.0F;
}

void PathTessellation2D::placeEdges(FillBuild& fill, float pixel) noexcept {
    if (fill.build.pixel == pixel) {
        return;
    }

    fill.build.pixel = pixel;
    const math::Rect2D& bounds = fill.bounds;
    std::vector<GpuVertex2D>& vertices = fill.build.triangles.vertices;
    for (std::size_t index = 0; index < fill.edge.size(); ++index) {
        const EdgePoint& point = fill.edge[index];
        const math::Vec2 move = point.offset * pixel;
        for (const auto& [vertex, place] : {std::pair(index * 2, point.place - move), std::pair(index * 2 + 1, point.place + move)}) {
            vertices[vertex].position = {place.x, place.y};
            vertices[vertex].uv = {(place.x - bounds.x) / bounds.width, (place.y - bounds.y) / bounds.height};
        }
    }
}

// Replaces `simplePoints` and `simpleCounts` with the simple outlines and holes of the union of the outlines, resolved on the grid of the scale.
void PathTessellation2D::resolveOutlines(const Path2D::Outlines& outlines, math::Polygon2D::FillRule rule, double scale) {
    Clipper2Lib::Paths64 subjects;
    subjects.reserve(outlines.counts.size());
    std::size_t first = 0;
    for (const std::uint32_t count : outlines.counts) {
        Clipper2Lib::Path64& subject = subjects.emplace_back();
        subject.reserve(count);
        for (std::size_t index = first; index < first + count; ++index) {
            const math::Vec2 point = outlines.points[index];
            subject.emplace_back(std::llround(static_cast<double>(point.x) * scale), std::llround(static_cast<double>(point.y) * scale));
        }

        first += count;
    }

    Clipper2Lib::Clipper64 clipper;
    clipper.PreserveCollinear(false);
    clipper.AddSubject(subjects);
    Clipper2Lib::Paths64 solution;
    if (!clipper.Execute(Clipper2Lib::ClipType::Union, rule == math::Polygon2D::FillRule::EvenOdd ? Clipper2Lib::FillRule::EvenOdd : Clipper2Lib::FillRule::NonZero, solution)) {
        throw std::runtime_error("The outlines of the path could not be resolved into a fill.");
    }

    simplePoints.clear();
    simpleCounts.clear();
    for (const Clipper2Lib::Path64& outline : solution) {
        for (const Clipper2Lib::Point64& point : outline) {
            simplePoints.push_back({static_cast<float>(static_cast<double>(point.x) / scale), static_cast<float>(static_cast<double>(point.y) / scale)});
        }

        simpleCounts.push_back(static_cast<std::uint32_t>(outline.size()));
    }
}

// Outlines with an area that neither cross nor touch themselves, and whose bounds share no point, are the simple outlines that their union gives by either rule, so a fill skips the union for them.
bool PathTessellation2D::isSimple(const Path2D::Outlines& outlines) {
    const std::span<const math::Vec2> corners = outlines.points;
    boxes.clear();
    std::size_t first = 0;
    for (const std::uint32_t count : outlines.counts) {
        const std::span<const math::Vec2> outline = corners.subspan(first, count);
        if (count < 3 || math::Geometry2D::signedArea(outline) == 0.0F) {
            return false;
        }

        const math::Rect2D bounds = math::Geometry2D::bounds(outline);
        boxes.push_back({.left = bounds.x, .right = bounds.x + bounds.width, .top = bounds.y, .bottom = bounds.y + bounds.height, .point = static_cast<std::uint32_t>(first)});
        first += count;
    }

    if (anyMeet({})) {
        return false;
    }

    first = 0;
    for (const std::uint32_t count : outlines.counts) {
        if (crossesItself(corners.subspan(first, count))) {
            return false;
        }

        first += count;
    }

    return true;
}

bool PathTessellation2D::crossesItself(std::span<const math::Vec2> outline) {
    boxes.clear();
    for (std::size_t index = 0; index < outline.size(); ++index) {
        const math::Vec2 start = outline[index];
        const math::Vec2 end = outline[(index + 1) % outline.size()];
        boxes.push_back({.left = std::min(start.x, end.x), .right = std::max(start.x, end.x), .top = std::min(start.y, end.y), .bottom = std::max(start.y, end.y), .point = static_cast<std::uint32_t>(index)});
    }

    return anyMeet(outline);
}

// Sorts the boxes by their left side and walks the pairs of boxes that share a point, comparing each box only with the boxes that start before it ends. Without an outline the boxes are whole outlines, and any such pair meets. With one they are its edges, and a pair meets where its edges touch, besides the corner that neighboring edges share, unless one of them folds back over the other there.
bool PathTessellation2D::anyMeet(std::span<const math::Vec2> outline) {
    std::ranges::sort(boxes, {}, &Box::left);
    const std::size_t count = outline.size();
    for (std::size_t first = 0; first < boxes.size(); ++first) {
        const Box& box = boxes[first];
        for (std::size_t second = first + 1; second < boxes.size() && boxes[second].left <= box.right; ++second) {
            const Box& other = boxes[second];
            if (other.top > box.bottom || box.top > other.bottom) {
                continue;
            }

            if (count == 0) {
                return true;
            }

            const std::size_t one = box.point;
            const std::size_t two = other.point;
            const math::Vec2 a = outline[one];
            const math::Vec2 b = outline[(one + 1) % count];
            const math::Vec2 c = outline[two];
            const math::Vec2 d = outline[(two + 1) % count];
            const bool follows = (one + 1) % count == two;
            const bool precedes = (two + 1) % count == one;
            if (follows ? foldsBack(a, b, d) : precedes ? foldsBack(c, a, b) : touch(a, b, c, d)) {
                return true;
            }
        }
    }

    return false;
}

// Whether the segment from `a` to `b` and the segment from `c` to `d` cross or share a point.
bool PathTessellation2D::touch(math::Vec2 a, math::Vec2 b, math::Vec2 c, math::Vec2 d) noexcept {
    const double abc = orient(a, b, c);
    const double abd = orient(a, b, d);
    const double cda = orient(c, d, a);
    const double cdb = orient(c, d, b);
    if (((abc > 0.0 && abd < 0.0) || (abc < 0.0 && abd > 0.0)) && ((cda > 0.0 && cdb < 0.0) || (cda < 0.0 && cdb > 0.0))) {
        return true;
    }

    return (abc == 0.0 && isWithin(a, b, c)) || (abd == 0.0 && isWithin(a, b, d)) || (cda == 0.0 && isWithin(c, d, a)) || (cdb == 0.0 && isWithin(c, d, b));
}

// Whether the edges that meet at the corner run back over each other, as at the tip of a spike.
bool PathTessellation2D::foldsBack(math::Vec2 before, math::Vec2 corner, math::Vec2 after) noexcept {
    const double backX = static_cast<double>(before.x) - static_cast<double>(corner.x);
    const double backY = static_cast<double>(before.y) - static_cast<double>(corner.y);
    const double aheadX = static_cast<double>(after.x) - static_cast<double>(corner.x);
    const double aheadY = static_cast<double>(after.y) - static_cast<double>(corner.y);
    return orient(before, corner, after) == 0.0 && backX * aheadX + backY * aheadY > 0.0;
}

// Twice the signed area of the triangle, which is 0 when its points stand on one line and has the sign of the way it turns otherwise.
double PathTessellation2D::orient(math::Vec2 a, math::Vec2 b, math::Vec2 c) noexcept {
    const double abX = static_cast<double>(b.x) - static_cast<double>(a.x);
    const double abY = static_cast<double>(b.y) - static_cast<double>(a.y);
    const double acX = static_cast<double>(c.x) - static_cast<double>(a.x);
    const double acY = static_cast<double>(c.y) - static_cast<double>(a.y);
    return abX * acY - abY * acX;
}

// Whether a point on the line of the segment from `a` to `b` lies within the segment.
bool PathTessellation2D::isWithin(math::Vec2 a, math::Vec2 b, math::Vec2 point) noexcept {
    return point.x >= std::min(a.x, b.x) && point.x <= std::max(a.x, b.x) && point.y >= std::min(a.y, b.y) && point.y <= std::max(a.y, b.y);
}

bool PathTessellation2D::isLook(const StrokeLook& look, const Stroke2D& value, math::Vec2 textureSize) noexcept {
    return value.width == look.width && value.join == look.join && value.cap == look.cap && value.miterLimit == look.miterLimit && value.textureMode == look.textureMode && value.textureLength == look.textureLength && textureSize == look.textureSize && value.dashOffset == look.dashOffset && std::ranges::equal(value.dashes, look.dashes);
}

const PathTessellation2D::Triangles& PathTessellation2D::getStroke(const Path2D& path, const Stroke2D& value, float pixel, math::Vec2 textureSize, StrokeBuilder2D& strokes) {
    if (!value.widths.empty() || !value.colors.empty()) {
        throw std::invalid_argument("A stroke of a path takes one width and one color, without widths or colors for each point.");
    }

    update(path);
    ++draws;
    StrokeBuild* replaced = &strokeBuilds.front();
    for (StrokeBuild& kept : strokeBuilds) {
        if (isCurrent(kept.build, pixel) && isLook(kept.look, value, textureSize)) {
            kept.build.used = draws;
            return kept.build.triangles;
        }

        if (kept.build.used < replaced->build.used) {
            replaced = &kept;
        }
    }

    ++builds;
    Build& build = replaced->build;
    build.revision = 0;
    path.flatten(pixel * kFlatness, build.outlines);
    buildStroke(*replaced, value, pixel, textureSize, strokes);
    build.revision = revision;
    build.pixel = pixel;
    build.used = draws;
    return build.triangles;
}

// Every outline strokes on its own, white and with rows that start at the top, which the draw tints for its texture.
void PathTessellation2D::buildStroke(StrokeBuild& stroke, const Stroke2D& value, float pixel, math::Vec2 textureSize, StrokeBuilder2D& strokes) {
    const Path2D::Outlines& outlines = stroke.build.outlines;
    Triangles& triangles = stroke.build.triangles;
    triangles.vertices.clear();
    triangles.indices.clear();
    Stroke2D white = value;
    white.color = math::Color::white();
    white.texture = {};
    std::size_t first = 0;
    for (std::size_t outline = 0; outline < outlines.counts.size(); ++outline) {
        const std::uint32_t count = outlines.counts[outline];
        white.closed = outlines.closed[outline] != 0;
        strokes.build(std::span(outlines.points).subspan(first, count), white, pixel, textureSize, {});
        first += count;

        const auto base = static_cast<std::uint32_t>(triangles.vertices.size());
        triangles.vertices.insert(triangles.vertices.end(), strokes.getVertices().begin(), strokes.getVertices().end());

        for (const std::uint32_t index : strokes.getIndices()) {
            triangles.indices.push_back(base + index);
        }
    }

    StrokeLook& look = stroke.look;
    look.width = value.width;
    look.join = value.join;
    look.cap = value.cap;
    look.miterLimit = value.miterLimit;
    look.textureMode = value.textureMode;
    look.textureLength = value.textureLength;
    look.textureSize = textureSize;
    look.dashOffset = value.dashOffset;
    look.dashes.assign(value.dashes.begin(), value.dashes.end());
}

} // namespace haylen::graphics2d
