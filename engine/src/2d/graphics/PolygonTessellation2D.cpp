#include "2d/graphics/PolygonTessellation2D.hpp"

#include <algorithm>
#include <cmath>

#include "2d/graphics/FrameStorage2D.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics2d {

const PathTessellation2D::Triangles& PolygonTessellation2D::getBands(const PolygonShape2D& shape, math::Vec2 size, float pixel, const Bands& bands) {
    bool current = false;
    Build& build = find(shape, size, pixel, false, bands, current);
    if (!current) {
        flatten(shape, size, pixel);
        buildBands(bands, size, build.triangles);
    }

    return build.triangles;
}

const PathTessellation2D::Triangles& PolygonTessellation2D::getGlass(const PolygonShape2D& shape, math::Vec2 size, float pixel, float margin, float depth) {
    Bands bands;
    bands.add(margin, math::Color::transparent());
    bands.add(-depth, math::Color::transparent());
    bool current = false;
    Build& build = find(shape, size, pixel, true, bands, current);
    if (current) {
        return build.triangles;
    }

    // The front stops where the shape closes, so each edge tells how deep it truly lies.
    flatten(shape, size, pixel);
    buildBands(bands, size, build.triangles);
    const std::size_t count = points.size();
    const std::array<float, 2> depths{-outer.advance(margin), inner.advance(depth)};
    for (std::size_t index = 0; index < build.triangles.vertices.size(); ++index) {
        const std::size_t point = index % count;
        const math::Vec2 normal = normals[(point + count - 1) % count] + normals[point];
        const math::Vec2 unit = normal.isZero() ? normals[point] : normal / normal.getLength();
        GpuVertex2D& vertex = build.triangles.vertices[index];
        vertex.uv[0] = depths[index / count];
        vertex.uv[1] = 0.0F;
        vertex.color = math::Color{unit.x * 0.5F + 0.5F, unit.y * 0.5F + 0.5F, 0.0F, 1.0F}.toRgba8();
    }

    return build.triangles;
}

std::span<const math::Vec2> PolygonTessellation2D::getOutline(const PolygonShape2D& shape, math::Vec2 size, float pixel, float distance) {
    flatten(shape, size, pixel);
    moved.clear();
    if (points.empty()) {
        return moved;
    }

    OutlineFront2D& front = distance > 0.0F ? outer : inner;
    front.start(points, normals, distance > 0.0F ? OutlineFront2D::Side::Outside : OutlineFront2D::Side::Inside);
    front.advance(std::fabs(distance));
    front.collectCorners(corners);
    FrameStorage2D::reserveFor(moved, corners.size());
    for (const std::uint32_t corner : corners) {
        moved.push_back(front.getPosition(corner));
    }

    return moved;
}

std::span<const math::Morph2D::Pair> PolygonTessellation2D::getPairs(const PolygonShape2D& shape, math::Vec2 size) {
    return getMorph(shape, size).getPairs();
}

void PolygonTessellation2D::tracePresent(const PolygonShape2D& shape, math::Vec2 size, math::RoundedPolygon2D::Outline& outline) {
    getMorph(shape, size).trace(shape.getProgress(), outline);
}

math::Vec2 PolygonTessellation2D::getRecentSize() const noexcept {
    const Morph& recent = *std::ranges::max_element(morphs, {}, &Morph::used);
    return recent.used > 0 ? recent.size : math::Vec2{1.0F, 1.0F};
}

const math::Morph2D& PolygonTessellation2D::getMorph(const PolygonShape2D& shape, math::Vec2 size) {
    ++draws;
    const auto kept = std::ranges::find_if(morphs, [size](const Morph& morph) { return morph.used > 0 && morph.size == size; });
    if (kept != morphs.end()) {
        kept->used = draws;
        return kept->morph;
    }

    Morph& morph = *std::ranges::min_element(morphs, {}, &Morph::used);
    morph.size = size;
    morph.used = draws;
    shape.traceEnds(size, startOutline, finishOutline);
    if (shape.isMorph()) {
        morph.morph.match(startOutline, finishOutline);
    } else {
        morph.morph.hold(startOutline);
    }

    return morph.morph;
}

// A point lies inside when a line from it to the right crosses the outline an odd count of times.
bool PolygonTessellation2D::contains(const PolygonShape2D& shape, math::Vec2 size, math::Vec2 point) {
    bool inside = false;
    for (const math::Morph2D::Pair& pair : getPairs(shape, size)) {
        const math::RoundedPolygon2D::Curve curve = pair.at(shape.getProgress());
        math::Vec2 from = curve.start;
        for (int step = 1; step <= kTouchSteps; ++step) {
            const math::Vec2 to = step == kTouchSteps ? curve.end : curve.evaluate(static_cast<float>(step) / static_cast<float>(kTouchSteps));
            if ((from.y > point.y) != (to.y > point.y) && point.x < from.x + (to.x - from.x) * (point.y - from.y) / (to.y - from.y)) {
                inside = !inside;
            }

            from = to;
        }
    }

    return inside;
}

PolygonTessellation2D::Build& PolygonTessellation2D::find(const PolygonShape2D& shape, math::Vec2 size, float pixel, bool glass, const Bands& bands, bool& current) {
    ++draws;
    const float progress = shape.isMorph() ? shape.getProgress() : 0.0F;
    const auto matches = [&](const Build& build) { return build.used > 0 && build.size == size && build.pixel == pixel && build.progress == progress && build.glass == glass && build.bands == bands; };
    const auto kept = std::ranges::find_if(builds, matches);
    current = kept != builds.end();
    Build& build = current ? *kept : *std::ranges::min_element(builds, {}, &Build::used);
    build.size = size;
    build.pixel = pixel;
    build.progress = progress;
    build.glass = glass;
    build.bands = bands;
    build.used = draws;
    return build;
}

// The steps of a curve follow from how far its controls bend at both ends of the morph, so their count stays as the progress changes. The error of a cubic curve cut into equal steps is at most three quarters of its largest second difference over the square of their count.
void PolygonTessellation2D::flatten(const PolygonShape2D& shape, math::Vec2 size, float pixel) {
    const auto bendOf = [](const math::RoundedPolygon2D::Curve& curve) { return std::max((curve.start - curve.first * 2.0F + curve.second).getLength(), (curve.first - curve.second * 2.0F + curve.end).getLength()); };
    const std::span<const math::Morph2D::Pair> pairs = getPairs(shape, size);
    const float progress = shape.getProgress();
    const float least = pixel * kLeastStep;
    flat.clear();
    for (const math::Morph2D::Pair& pair : pairs) {
        const float bend = std::max(bendOf(pair.start), bendOf(pair.finish));
        const int steps = std::clamp(static_cast<int>(std::ceil(std::sqrt(std::min(0.75F * bend / (kFlatness * pixel), static_cast<float>(kMaxSteps * kMaxSteps))))), 1, kMaxSteps);
        const math::RoundedPolygon2D::Curve curve = pair.at(progress);
        FrameStorage2D::reserveFor(flat, flat.size() + static_cast<std::size_t>(steps));
        for (int step = 0; step < steps; ++step) {
            addPoint(curve.evaluate(static_cast<float>(step) / static_cast<float>(steps)), least);
        }
    }

    while (flat.size() > 1 && math::Vec2::distance(flat.front(), flat.back()) <= least) {
        flat.pop_back();
    }

    roundCorners();
}

void PolygonTessellation2D::addPoint(math::Vec2 point, float least) {
    if (flat.empty() || math::Vec2::distance(flat.back(), point) > least) {
        flat.push_back(point);
    }
}

void PolygonTessellation2D::roundCorners() {
    points.clear();
    normals.clear();
    const std::size_t count = flat.size();
    if (count < 3) {
        return;
    }

    FrameStorage2D::reserveFor(points, count);
    FrameStorage2D::reserveFor(normals, count);
    // clang-format off
    const auto normalOf = [this, count](std::size_t index) {
        const math::Vec2 along = flat[(index + 1) % count] - flat[index];
        return math::Vec2{along.y, -along.x} / along.getLength();
    };
    // clang-format on
    math::Vec2 before = normalOf(count - 1);
    for (std::size_t index = 0; index < count; ++index) {
        const math::Vec2 after = normalOf(index);
        addCorner(flat[index], before, after);
        before = after;
    }
}

// The miter of a corner is as long as one over the cosine of half its turn. A corner past the limit repeats its point with normals that turn in even steps, whose edges open into an arc on the side that they face.
void PolygonTessellation2D::addCorner(math::Vec2 point, math::Vec2 before, math::Vec2 after) {
    const float opening = 1.0F + math::Vec2::dot(before, after);
    if (opening * kMiterLimit * kMiterLimit < 2.0F) {
        const float turn = math::Math::atan2(math::Vec2::cross(before, after), math::Vec2::dot(before, after));
        const int steps = static_cast<int>(std::ceil(std::fabs(turn) / kRoundStep));
        for (int step = 1; step < steps; ++step) {
            FrameStorage2D::append(points, point);
            FrameStorage2D::append(normals, before.rotated(turn * static_cast<float>(step) / static_cast<float>(steps)));
        }
    }

    FrameStorage2D::append(points, point);
    FrameStorage2D::append(normals, after);
}

void PolygonTessellation2D::buildBands(const Bands& bands, math::Vec2 size, PathTessellation2D::Triangles& triangles) {
    triangles.vertices.clear();
    triangles.indices.clear();
    const std::size_t count = points.size();
    if (count == 0) {
        return;
    }

    FrameStorage2D::reserveFor(triangles.vertices, count * bands.count);
    triangles.vertices.resize(count * bands.count);
    outer.start(points, normals, OutlineFront2D::Side::Outside);
    inner.start(points, normals, OutlineFront2D::Side::Inside);
    for (std::size_t edge = bands.count; edge-- > 0;) {
        if (bands.edges[edge].distance > 0.0F) {
            placeEdge(outer, bands.edges[edge], edge, size, triangles);
        }
    }

    for (std::size_t edge = 0; edge < bands.count; ++edge) {
        if (!(bands.edges[edge].distance > 0.0F)) {
            placeEdge(inner, bands.edges[edge], edge, size, triangles);
        }
    }

    FrameStorage2D::reserveFor(triangles.indices, count * bands.count * 6);
    for (std::size_t edge = 0; edge + 1 < bands.count; ++edge) {
        for (std::size_t point = 0; point < count; ++point) {
            const auto from = static_cast<std::uint32_t>(edge * count + point);
            const auto to = static_cast<std::uint32_t>(edge * count + (point + 1) % count);
            const auto step = static_cast<std::uint32_t>(count);
            triangles.indices.insert(triangles.indices.end(), {from, to, from + step, from + step, to, to + step});
        }
    }

    if (bands.filled) {
        fillInside(bands.edges[bands.count - 1].distance > 0.0F ? outer : inner, bands.count - 1, triangles);
    }
}

void PolygonTessellation2D::placeEdge(OutlineFront2D& front, const Edge& edge, std::size_t index, math::Vec2 size, PathTessellation2D::Triangles& triangles) {
    front.advance(std::fabs(edge.distance));
    const std::uint32_t color = edge.color.toRgba8();
    const std::size_t count = points.size();
    for (std::size_t point = 0; point < count; ++point) {
        const math::Vec2 position = front.getPosition(point);
        triangles.vertices[index * count + point] = {{position.x, position.y}, {position.x / size.x, position.y / size.y}, color};
    }
}

void PolygonTessellation2D::fillInside(const OutlineFront2D& front, std::size_t edge, PathTessellation2D::Triangles& triangles) {
    front.collectCorners(corners);
    const std::size_t first = edge * points.size();
    moved.clear();
    FrameStorage2D::reserveFor(moved, corners.size());
    for (const std::uint32_t corner : corners) {
        const GpuVertex2D& vertex = triangles.vertices[first + corner];
        moved.push_back({vertex.position[0], vertex.position[1]});
    }

    const std::array<std::uint32_t, 1> counts{static_cast<std::uint32_t>(moved.size())};
    triangulator.triangulate(moved, counts);
    FrameStorage2D::reserveFor(triangles.indices, triangles.indices.size() + triangulator.getTriangles().size());
    for (const std::uint32_t point : triangulator.getTriangles()) {
        triangles.indices.push_back(static_cast<std::uint32_t>(first) + corners[point]);
    }
}

} // namespace haylen::graphics2d
