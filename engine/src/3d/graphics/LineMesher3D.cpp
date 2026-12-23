#include "3d/graphics/LineMesher3D.hpp"

#include <array>
#include <cmath>

#include "haylen/math/Color.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

void LineMesher3D::findSegments(const LineData3D& data, std::vector<Segment>& segments, std::vector<std::uint32_t>& places) {
    segments.clear();
    const auto count = static_cast<std::uint32_t>(data.points.size());
    if (data.segments) {
        for (std::uint32_t point = 0; point + 1 < count; point += 2) {
            if (data.points[point] != data.points[point + 1]) {
                segments.push_back({.from = point, .to = point + 1});
            }
        }

        return;
    }

    const std::size_t lines = data.starts.empty() ? 1 : data.starts.size();
    for (std::size_t line = 0; line < lines; ++line) {
        const std::uint32_t begin = data.starts.empty() ? 0 : data.starts[line];
        const std::uint32_t end = line + 1 < data.starts.size() ? data.starts[line + 1] : count;
        findLine(data, begin, end, places, segments);
    }
}

void LineMesher3D::findLine(const LineData3D& data, std::uint32_t begin, std::uint32_t end, std::vector<std::uint32_t>& places, std::vector<Segment>& segments) {
    places.clear();
    for (std::uint32_t point = begin; point < end; ++point) {
        if (places.empty() || data.points[places.back()] != data.points[point]) {
            places.push_back(point);
        }
    }

    while (data.closed && places.size() > 1 && data.points[places.back()] == data.points[places.front()]) {
        places.pop_back();
    }

    // Two points close into the segment between them.
    const std::size_t count = places.size();
    const bool closed = data.closed && count > 2;
    for (std::size_t index = 0; index + (closed ? 0 : 1) < count; ++index) {
        const bool first = index == 0;
        const bool last = index + 2 >= count;
        segments.push_back({
            .from = places[index],
            .to = places[(index + 1) % count],
            .before = !first ? places[index - 1] : (closed ? places.back() : kNone),
            .after = !last || closed ? places[(index + 2) % count] : kNone,
        });
    }
}

// The direction folds onto an octahedron as `line3d_unfold` of `line3d.glsl` unfolds it.
math::Vec2 LineMesher3D::fold(const LineData3D& data, std::uint32_t from, std::uint32_t neighbor) noexcept {
    if (neighbor == kNone) {
        return {kOpenEnd, kOpenEnd};
    }

    const math::Vec3 direction = (data.points[neighbor] - data.points[from]).getNormalized();
    const float reach = std::abs(direction.x) + std::abs(direction.y) + std::abs(direction.z);
    if (!(reach > 0.0F)) {
        return {kOpenEnd, kOpenEnd};
    }

    const math::Vec2 flat{direction.x / reach, direction.y / reach};
    if (direction.z >= 0.0F) {
        return flat;
    }

    return {std::copysign(1.0F - std::abs(flat.y), flat.x), std::copysign(1.0F - std::abs(flat.x), flat.y)};
}

void LineMesher3D::writeVertices(const LineData3D& data, std::span<const Segment> segments, std::size_t capacity, MeshData3D& mesh) {
    const std::size_t vertices = capacity * kSegmentVertices;
    mesh.positions.resize(vertices);
    mesh.normals.resize(vertices);
    mesh.tangents.resize(vertices);
    mesh.uv0.resize(vertices);
    mesh.uv1.resize(vertices);
    mesh.colors.resize(vertices);

    // The distance starts again at a segment that does not go on from the one before it.
    float distance = 0.0F;
    std::uint32_t reached = kNone;
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const Segment& segment = segments[index];
        const math::Vec3 from = data.points[segment.from];
        const math::Vec3 to = data.points[segment.to];
        const math::Vec2 before = fold(data, segment.from, segment.before);
        const math::Vec2 after = fold(data, segment.to, segment.after);
        const math::Vec2 widths = data.widths.empty() ? math::Vec2{1.0F, 1.0F} : math::Vec2{data.widths[segment.from], data.widths[segment.to]};
        const std::array<math::Color, 2> colors{data.colors.empty() ? math::Color::white() : data.colors[segment.from].getLinear(), data.colors.empty() ? math::Color::white() : data.colors[segment.to].getLinear()};
        const bool goesOn = segment.from == reached && segment.before != kNone;
        const float start = goesOn ? distance : 0.0F;
        distance = start + math::Vec3::distance(from, to);
        reached = segment.to;

        // The bits of a corner say its end, its side and whether it lies past the end.
        for (std::size_t corner = 0; corner < kSegmentVertices; ++corner) {
            const bool last = (corner & 1U) != 0;
            const std::size_t vertex = index * kSegmentVertices + corner;
            mesh.positions[vertex] = last ? to : from;
            mesh.normals[vertex] = last ? from : to;
            mesh.tangents[vertex] = {before.x, before.y, after.x, after.y};
            mesh.uv0[vertex] = {static_cast<float>(corner), last ? distance : start};
            mesh.uv1[vertex] = widths;
            mesh.colors[vertex] = colors[last ? 1 : 0];
        }
    }
}

// The body between the ends and the parts past the first and past the last end, two triangles each.
void LineMesher3D::writeIndices(std::size_t capacity, std::vector<std::uint32_t>& indices) {
    constexpr std::array<std::uint32_t, kSegmentIndices> kCorners{0, 1, 3, 0, 3, 2, 4, 0, 2, 4, 2, 6, 1, 5, 7, 1, 7, 3};
    indices.clear();
    indices.reserve(capacity * kSegmentIndices);
    for (std::size_t segment = 0; segment < capacity; ++segment) {
        for (const std::uint32_t corner : kCorners) {
            indices.push_back(static_cast<std::uint32_t>(segment * kSegmentVertices) + corner);
        }
    }
}

} // namespace haylen::graphics3d
