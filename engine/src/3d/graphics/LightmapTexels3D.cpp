#include "3d/graphics/LightmapTexels3D.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

#include "3d/graphics/NormalTurn3D.hpp"
#include "haylen/math/Mat3.hpp"

namespace haylen::graphics3d {

LightmapTexels3D::LightmapTexels3D(const MeshData3D& data, const math::Mat4& place, int columns, int rows) : mesh(data), width(columns), height(rows) {
    positions.reserve(mesh.positions.size());
    for (const math::Vec3& position : mesh.positions) {
        positions.push_back(place.apply(position));
    }

    const math::Mat3 turn = NormalTurn3D::of(place);
    normals.reserve(mesh.normals.size());
    for (const math::Vec3& normal : mesh.normals) {
        const math::Vec3 turned = turn * normal;
        normals.push_back(turned.getLength() > 0.0F ? turned.getNormalized() : math::Vec3{});
    }

    side = place.getDeterminant() < 0.0F ? -1.0F : 1.0F;
    joinCharts();

    const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    triangles.assign(count * kPoints, kNone);
    outside.assign(count, false);
    for (std::uint32_t triangle = 0; triangle < charts.size(); ++triangle) {
        cover(triangle);
    }

    std::vector<float> distances(count, kReach * kReach);
    for (std::uint32_t triangle = 0; triangle < charts.size(); ++triangle) {
        surround(triangle, distances);
    }
}

// Vertices that lie at one place of the mesh and of the lightmap are one, however many the mesh keeps for its other attributes.
void LightmapTexels3D::joinCharts() {
    std::vector<std::uint32_t> parents(positions.size());
    std::iota(parents.begin(), parents.end(), 0U);
    // clang-format off
    const auto find = [&parents](std::uint32_t vertex) {
        while (parents[vertex] != vertex) {
            parents[vertex] = parents[parents[vertex]];
            vertex = parents[vertex];
        }

        return vertex;
    };
    const auto join = [&parents, &find](std::uint32_t first, std::uint32_t second) {
        const std::uint32_t one = find(first);
        const std::uint32_t other = find(second);
        parents[std::max(one, other)] = std::min(one, other);
    };
    // clang-format on
    std::map<std::array<float, 5>, std::uint32_t> places;
    for (std::uint32_t vertex = 0; vertex < positions.size(); ++vertex) {
        const math::Vec3 position = mesh.positions[vertex];
        const math::Vec2 place = mesh.uv1[vertex];
        join(places.emplace(std::array{position.x, position.y, position.z, place.x, place.y}, vertex).first->second, vertex);
    }

    const auto count = static_cast<std::uint32_t>(mesh.getIndexCount() / 3);
    for (std::uint32_t triangle = 0; triangle < count; ++triangle) {
        join(mesh.getCorner(triangle * 3), mesh.getCorner(triangle * 3 + 1));
        join(mesh.getCorner(triangle * 3), mesh.getCorner(triangle * 3 + 2));
    }

    charts.reserve(count);
    for (std::uint32_t triangle = 0; triangle < count; ++triangle) {
        charts.push_back(find(mesh.getCorner(triangle * 3)));
    }
}

std::array<math::Vec2, 3> LightmapTexels3D::getCorners(std::uint32_t triangle) const noexcept {
    const math::Vec2 size{static_cast<float>(width), static_cast<float>(height)};
    return {mesh.uv1[mesh.getCorner(triangle * 3)] * size, mesh.uv1[mesh.getCorner(triangle * 3 + 1)] * size, mesh.uv1[mesh.getCorner(triangle * 3 + 2)] * size};
}

// The first triangle over a point keeps it.
void LightmapTexels3D::cover(std::uint32_t triangle) {
    const std::array<math::Vec2, 3> corners = getCorners(triangle);
    const math::Vec2 low = math::Vec2::min(math::Vec2::min(corners[0], corners[1]), corners[2]);
    const math::Vec2 high = math::Vec2::max(math::Vec2::max(corners[0], corners[1]), corners[2]);
    const int left = std::clamp(static_cast<int>(std::floor(low.x)), 0, width);
    const int right = std::clamp(static_cast<int>(std::ceil(high.x)), 0, width);
    const int top = std::clamp(static_cast<int>(std::floor(low.y)), 0, height);
    const int bottom = std::clamp(static_cast<int>(std::ceil(high.y)), 0, height);
    for (int row = top; row < bottom; ++row) {
        for (int column = left; column < right; ++column) {
            const std::size_t first = (static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column)) * kPoints;
            for (std::size_t point = 0; point < kPoints; ++point) {
                std::uint32_t& kept = triangles[first + point];
                if (kept == kNone && getShares(corners, math::Vec2{static_cast<float>(column), static_cast<float>(row)} + kPlaces[point])) {
                    kept = triangle;
                }
            }
        }
    }
}

void LightmapTexels3D::surround(std::uint32_t triangle, std::vector<float>& distances) {
    const std::array<math::Vec2, 3> corners = getCorners(triangle);
    const math::Vec2 low = math::Vec2::min(math::Vec2::min(corners[0], corners[1]), corners[2]);
    const math::Vec2 high = math::Vec2::max(math::Vec2::max(corners[0], corners[1]), corners[2]);
    const int left = std::clamp(static_cast<int>(std::floor(low.x - kReach)), 0, width);
    const int right = std::clamp(static_cast<int>(std::ceil(high.x + kReach)), 0, width);
    const int top = std::clamp(static_cast<int>(std::floor(low.y - kReach)), 0, height);
    const int bottom = std::clamp(static_cast<int>(std::ceil(high.y + kReach)), 0, height);
    for (int row = top; row < bottom; ++row) {
        for (int column = left; column < right; ++column) {
            const std::size_t texel = static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column);
            const auto points = triangles.begin() + static_cast<std::ptrdiff_t>(texel * kPoints);
            const bool covered = !outside[texel] && std::any_of(points, points + static_cast<std::ptrdiff_t>(kPoints), [](std::uint32_t kept) { return kept != kNone; });
            if (covered) {
                continue;
            }

            const math::Vec2 middle{static_cast<float>(column) + 0.5F, static_cast<float>(row) + 0.5F};
            const math::Vec3 shares = getNearestShares(corners, middle);
            const float distance = math::Vec2::distanceSquared(middle, corners[0] * shares.x + corners[1] * shares.y + corners[2] * shares.z);
            if (distance < distances[texel]) {
                distances[texel] = distance;
                triangles[texel * kPoints] = triangle;
                outside[texel] = true;
            }
        }
    }
}

std::optional<math::Vec3> LightmapTexels3D::getShares(const std::array<math::Vec2, 3>& corners, math::Vec2 place) noexcept {
    const float area = math::Vec2::cross(corners[1] - corners[0], corners[2] - corners[0]);
    if (area == 0.0F) {
        return std::nullopt;
    }

    const float first = math::Vec2::cross(corners[1] - place, corners[2] - place) / area;
    const float second = math::Vec2::cross(corners[2] - place, corners[0] - place) / area;
    const float third = 1.0F - first - second;
    return first >= 0.0F && second >= 0.0F && third >= 0.0F ? std::optional(math::Vec3{first, second, third}) : std::nullopt;
}

math::Vec3 LightmapTexels3D::getNearestShares(const std::array<math::Vec2, 3>& corners, math::Vec2 place) noexcept {
    if (const std::optional<math::Vec3> inside = getShares(corners, place)) {
        return *inside;
    }

    std::array<float, 3> nearest{1.0F, 0.0F, 0.0F};
    float shortest = std::numeric_limits<float>::max();
    for (std::size_t edge = 0; edge < corners.size(); ++edge) {
        const std::size_t next = (edge + 1) % corners.size();
        const math::Vec2 along = corners[next] - corners[edge];
        const float length = along.getLengthSquared();
        const float share = length > 0.0F ? std::clamp(math::Vec2::dot(place - corners[edge], along) / length, 0.0F, 1.0F) : 0.0F;
        const float distance = math::Vec2::distanceSquared(place, corners[edge] + along * share);
        if (distance < shortest) {
            shortest = distance;
            nearest = {};
            nearest[edge] = 1.0F - share;
            nearest[next] = share;
        }
    }

    return {nearest[0], nearest[1], nearest[2]};
}

std::uint32_t LightmapTexels3D::getChart(std::size_t texel) const noexcept {
    for (std::size_t point = 0; point < kPoints; ++point) {
        const std::uint32_t triangle = triangles[texel * kPoints + point];
        if (triangle != kNone) {
            return charts[triangle];
        }
    }

    return kNoChart;
}

std::uint32_t LightmapTexels3D::getCovering(int column, int row) const noexcept {
    const std::size_t texel = static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column);
    return outside[texel] ? kNoChart : getChart(texel);
}

// Each pair of texels is met once, from the one that comes later in the image.
bool LightmapTexels3D::hasCloseCharts() const noexcept {
    for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
            const std::uint32_t chart = getCovering(column, row);
            if (chart == kNoChart) {
                continue;
            }

            for (int above = std::max(row - kFree, 0); above <= row; ++above) {
                const int right = above == row ? column : std::min(column + kFree + 1, width);
                for (int beside = std::max(column - kFree, 0); beside < right; ++beside) {
                    const std::uint32_t other = getCovering(beside, above);
                    if (other != kNoChart && other != chart) {
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

std::size_t LightmapTexels3D::collect(std::size_t texel, std::array<Surface, kPoints>& surfaces) const {
    const math::Vec2 corner{static_cast<float>(texel % static_cast<std::size_t>(width)), static_cast<float>(texel / static_cast<std::size_t>(width))};
    if (outside[texel]) {
        const std::uint32_t triangle = triangles[texel * kPoints];
        surfaces[0] = makeSurface(triangle, getNearestShares(getCorners(triangle), corner + math::Vec2{0.5F, 0.5F}));
        return 1;
    }

    std::size_t count = 0;
    for (std::size_t point = 0; point < kPoints; ++point) {
        const std::uint32_t triangle = triangles[texel * kPoints + point];
        if (triangle != kNone) {
            surfaces[count++] = makeSurface(triangle, getNearestShares(getCorners(triangle), corner + kPlaces[point]));
        }
    }

    return count;
}

// The point rises to the mean of the planes that the smooth normals of the corners span, where those lie above the triangle.
LightmapTexels3D::Surface LightmapTexels3D::makeSurface(std::uint32_t triangle, math::Vec3 shares) const {
    const std::array<std::uint32_t, 3> vertices{mesh.getCorner(triangle * 3), mesh.getCorner(triangle * 3 + 1), mesh.getCorner(triangle * 3 + 2)};
    const std::array<float, 3> weights{shares.x, shares.y, shares.z};
    const math::Vec3 first = positions[vertices[0]];
    const math::Vec3 across = math::Vec3::cross(positions[vertices[1]] - first, positions[vertices[2]] - first) * side;
    Surface surface{.flat = across.getLength() > 0.0F ? across.getNormalized() : math::Vec3::up()};
    for (std::size_t corner = 0; corner < vertices.size(); ++corner) {
        surface.point = surface.point + positions[vertices[corner]] * weights[corner];
    }

    if (normals.empty()) {
        surface.normal = surface.flat;
        setFrame(surface, triangle);
        return surface;
    }

    math::Vec3 smooth;
    math::Vec3 rise;
    for (std::size_t corner = 0; corner < vertices.size(); ++corner) {
        const math::Vec3 normal = normals[vertices[corner]];
        const float below = math::Vec3::dot(positions[vertices[corner]] - surface.point, normal);
        smooth = smooth + normal * weights[corner];
        rise = rise + normal * (std::max(below, 0.0F) * weights[corner]);
    }

    const bool faces = math::Vec3::dot(smooth, surface.flat) > 0.0F;
    surface.normal = faces ? smooth.getNormalized() : surface.flat;
    surface.point = faces ? surface.point + rise : surface.point;
    setFrame(surface, triangle);
    return surface;
}

void LightmapTexels3D::setFrame(Surface& surface, std::uint32_t triangle) const {
    const std::array<std::uint32_t, 3> vertices{mesh.getCorner(triangle * 3), mesh.getCorner(triangle * 3 + 1), mesh.getCorner(triangle * 3 + 2)};
    const math::Vec3 first = positions[vertices[1]] - positions[vertices[0]];
    const math::Vec3 second = positions[vertices[2]] - positions[vertices[0]];
    const math::Vec2 firstPlace = mesh.uv1[vertices[1]] - mesh.uv1[vertices[0]];
    const math::Vec2 secondPlace = mesh.uv1[vertices[2]] - mesh.uv1[vertices[0]];
    const float turn = math::Vec3::dot(surface.normal, math::Vec3::cross(first, second)) < 0.0F ? -1.0F : 1.0F;
    const math::Vec3 firstAcross = math::Vec3::cross(second, surface.normal) * turn;
    const math::Vec3 secondAcross = math::Vec3::cross(surface.normal, first) * turn;
    const math::Vec3 grows = firstAcross * firstPlace.x + secondAcross * secondPlace.x;
    const math::Vec3 falls = -(firstAcross * firstPlace.y + secondAcross * secondPlace.y);
    if (grows.getLength() <= 0.0F) {
        return;
    }

    surface.across = grows.getNormalized();
    surface.up = math::Vec3::cross(surface.normal, surface.across);
    surface.up = math::Vec3::dot(surface.up, falls) < 0.0F ? -surface.up : surface.up;
}

} // namespace haylen::graphics3d
