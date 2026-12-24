#include "2d/graphics/MeshFringe2D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

#include "2d/graphics/FrameStorage2D.hpp"
#include "2d/graphics/PolygonMesh2D.hpp"

namespace haylen::graphics2d {

std::array<std::uint32_t, 2> MeshFringe2D::keyOf(const GpuVertex2D& vertex) noexcept {
    return {std::bit_cast<std::uint32_t>(vertex.position[0]), std::bit_cast<std::uint32_t>(vertex.position[1])};
}

const MeshFringe2D::Corner* MeshFringe2D::findCorner(const GpuVertex2D& vertex) const noexcept {
    const std::array<std::uint32_t, 2> key = keyOf(vertex);
    const auto found = std::ranges::lower_bound(corners, key, {}, &Corner::key);
    return found != corners.end() && found->key == key ? &*found : nullptr;
}

math::Vec2 MeshFringe2D::positionOf(const GpuVertex2D& vertex) noexcept {
    return {vertex.position[0], vertex.position[1]};
}

void MeshFringe2D::build(std::span<const GpuVertex2D> meshVertices, std::span<const std::uint32_t> meshIndices, float pixel, EdgeColor2D edgeColor) {
    collectEdges(meshVertices, meshIndices);
    findOutline();
    FrameStorage2D::reserveFor(vertices, meshVertices.size() + outline.size() * 2);
    vertices.assign(meshVertices.begin(), meshVertices.end());
    FrameStorage2D::reserveFor(indices, meshIndices.size() + outline.size() * 6);
    indices.assign(meshIndices.begin(), meshIndices.end());
    placeCorners(pixel * 0.5F);
    addFringe(meshVertices, edgeColor);
}

// Every edge of a triangle with an area of a finite size, with its normal turned away from the third vertex of the triangle.
void MeshFringe2D::collectEdges(std::span<const GpuVertex2D> meshVertices, std::span<const std::uint32_t> meshIndices) {
    edges.clear();
    for (std::size_t first = 0; first + 2 < meshIndices.size(); first += 3) {
        const std::array<std::uint32_t, 3> points{meshIndices[first], meshIndices[first + 1], meshIndices[first + 2]};
        const std::array<math::Vec2, 3> places{positionOf(meshVertices[points[0]]), positionOf(meshVertices[points[1]]), positionOf(meshVertices[points[2]])};
        const float area = math::Vec2::cross(places[1] - places[0], places[2] - places[0]);
        if (area == 0.0F || !std::isfinite(area)) {
            continue;
        }

        for (std::size_t side = 0; side < 3; ++side) {
            const std::size_t next = (side + 1) % 3;
            const math::Vec2 delta = places[next] - places[side];
            math::Vec2 normal = math::Vec2{delta.y, -delta.x}.getNormalized();
            if (math::Vec2::dot(normal, places[(side + 2) % 3] - places[side]) > 0.0F) {
                normal = -normal;
            }

            const std::array<std::uint32_t, 2> start = keyOf(meshVertices[points[side]]);
            const std::array<std::uint32_t, 2> end = keyOf(meshVertices[points[next]]);
            const std::array<std::uint32_t, 4> key = start < end ? std::array{start[0], start[1], end[0], end[1]} : std::array{end[0], end[1], start[0], start[1]};
            FrameStorage2D::append(edges, {.key = key, .from = points[side], .to = points[next], .normal = normal});
        }
    }
}

// The edges that no other triangle shares are the outline.
void MeshFringe2D::findOutline() {
    std::ranges::sort(edges, {}, &Edge::key);
    outline.clear();
    for (std::size_t start = 0; start < edges.size();) {
        std::size_t end = start + 1;
        while (end < edges.size() && edges[end].key == edges[start].key) {
            ++end;
        }

        if (end - start == 1) {
            FrameStorage2D::append(outline, edges[start]);
        }

        start = end;
    }
}

// Each place on the outline moves where the lines of the edges that meet there meet once each moves half a pixel along its normal.
void MeshFringe2D::placeCorners(float half) {
    corners.clear();
    FrameStorage2D::reserveFor(corners, outline.size() * 2);
    for (const Edge& edge : outline) {
        corners.push_back({.key = keyOf(vertices[edge.from]), .normal = edge.normal});
        corners.push_back({.key = keyOf(vertices[edge.to]), .normal = edge.normal});
    }

    std::ranges::sort(corners, {}, &Corner::key);
    std::size_t kept = 0;
    for (std::size_t start = 0; start < corners.size();) {
        std::size_t end = start + 1;
        math::Vec2 sum = corners[start].normal;
        while (end < corners.size() && corners[end].key == corners[start].key) {
            sum += corners[end].normal;
            ++end;
        }

        // Normals that cancel each other leave a corner with no way out, so its fringe stays on it.
        math::Vec2 offset;
        if (end - start == 2) {
            offset = PolygonMesh2D::getOffset(corners[start].normal, corners[start + 1].normal, half, half, half * kMiterLimit);
        } else if (!sum.isZero()) {
            offset = sum.getNormalized() * half;
        }

        corners[kept++] = {.key = corners[start].key, .offset = offset};
        start = end;
    }

    corners.resize(kept);
}

// The outline moves half a pixel in, and every edge of it gains a fringe whose outer side fades to nothing half a pixel out.
void MeshFringe2D::addFringe(std::span<const GpuVertex2D> meshVertices, EdgeColor2D edgeColor) {
    for (GpuVertex2D& vertex : vertices) {
        if (const Corner* corner = findCorner(vertex); corner != nullptr) {
            vertex.position[0] -= corner->offset.x;
            vertex.position[1] -= corner->offset.y;
        }
    }

    for (const Edge& edge : outline) {
        const auto base = static_cast<std::uint32_t>(vertices.size());

        for (const std::uint32_t point : {edge.from, edge.to}) {
            GpuVertex2D outer = vertices[point];
            const Corner& corner = *findCorner(meshVertices[point]);
            outer.position[0] = meshVertices[point].position[0] + corner.offset.x;
            outer.position[1] = meshVertices[point].position[1] + corner.offset.y;
            outer.color = edgeColor.clear(outer.color);
            vertices.push_back(outer);
        }

        indices.insert(indices.end(), {edge.from, edge.to, base + 1U, edge.from, base + 1U, base});
    }
}

} // namespace haylen::graphics2d
