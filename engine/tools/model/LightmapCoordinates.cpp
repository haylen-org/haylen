#include "model/LightmapCoordinates.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/math/Vec3.hpp"

namespace haylen::tools::model {

bool LightmapCoordinates::isValid(const graphics3d::MeshData3D& mesh) {
    if (mesh.uv1.empty() || !std::ranges::all_of(mesh.uv1, [](math::Vec2 place) { return place.x >= 0.0F && place.x <= 1.0F && place.y >= 0.0F && place.y <= 1.0F; })) {
        return false;
    }

    std::vector<std::uint8_t> covered(std::size_t{kCells} * kCells);
    double area = 0.0;
    double lost = 0.0;
    for (std::uint32_t corner = 0; corner + 2 < mesh.getIndexCount(); corner += 3) {
        const std::uint32_t first = mesh.getCorner(corner);
        const std::uint32_t second = mesh.getCorner(corner + 1);
        const std::uint32_t third = mesh.getCorner(corner + 2);
        const double size = math::Vec3::cross(mesh.positions[second] - mesh.positions[first], mesh.positions[third] - mesh.positions[first]).getLength();
        const math::Vec2 across = mesh.uv1[second] - mesh.uv1[first];
        const math::Vec2 down = mesh.uv1[third] - mesh.uv1[first];
        area += size;
        lost += across.x * down.y == across.y * down.x ? size : 0.0;
        if (overlaps(mesh.uv1[first], mesh.uv1[second], mesh.uv1[third], covered)) {
            return false;
        }
    }

    return area > 0.0 && lost <= area * kLostArea;
}

// A middle on an edge belongs to neither side, so triangles that share an edge never overlap there.
bool LightmapCoordinates::overlaps(math::Vec2 first, math::Vec2 second, math::Vec2 third, std::span<std::uint8_t> covered) noexcept {
    static constexpr float kInside = 1.0e-4F;
    const math::Vec2 a = first * static_cast<float>(kCells);
    const math::Vec2 b = second * static_cast<float>(kCells);
    const math::Vec2 c = third * static_cast<float>(kCells);
    const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (area == 0.0F) {
        return false;
    }

    const int left = std::max(static_cast<int>(std::min({a.x, b.x, c.x}) - 0.5F), 0);
    const int right = std::min(static_cast<int>(std::max({a.x, b.x, c.x})), kCells - 1);
    const int top = std::max(static_cast<int>(std::min({a.y, b.y, c.y}) - 0.5F), 0);
    const int bottom = std::min(static_cast<int>(std::max({a.y, b.y, c.y})), kCells - 1);
    for (int row = top; row <= bottom; ++row) {
        for (int column = left; column <= right; ++column) {
            const math::Vec2 middle{static_cast<float>(column) + 0.5F, static_cast<float>(row) + 0.5F};
            const float shareB = ((middle.x - a.x) * (c.y - a.y) - (middle.y - a.y) * (c.x - a.x)) / area;
            const float shareC = ((b.x - a.x) * (middle.y - a.y) - (b.y - a.y) * (middle.x - a.x)) / area;
            if (std::min({shareB, shareC, 1.0F - shareB - shareC}) <= kInside) {
                continue;
            }

            std::uint8_t& cell = covered[static_cast<std::size_t>(row) * kCells + static_cast<std::size_t>(column)];
            if (cell != 0) {
                return true;
            }

            cell = 1;
        }
    }

    return false;
}

math::Vec2 LightmapCoordinates::getScale(const graphics3d::MeshData3D& mesh, const math::Mat4& place) {
    double across = 0.0;
    double down = 0.0;
    double whole = 0.0;
    for (std::uint32_t corner = 0; corner + 2 < mesh.getIndexCount(); corner += 3) {
        const std::uint32_t first = mesh.getCorner(corner);
        const std::uint32_t second = mesh.getCorner(corner + 1);
        const std::uint32_t third = mesh.getCorner(corner + 2);
        const math::Vec3 alongSecond = place.applyVector(mesh.positions[second] - mesh.positions[first]);
        const math::Vec3 alongThird = place.applyVector(mesh.positions[third] - mesh.positions[first]);
        const math::Vec2 toSecond = mesh.uv1[second] - mesh.uv1[first];
        const math::Vec2 toThird = mesh.uv1[third] - mesh.uv1[first];
        across += (alongSecond * toThird.y - alongThird * toSecond.y).getLength();
        down += (alongThird * toSecond.x - alongSecond * toThird.x).getLength();
        whole += std::abs(toSecond.x * toThird.y - toThird.x * toSecond.y);
    }

    return whole > 0.0 ? math::Vec2{static_cast<float>(across / whole), static_cast<float>(down / whole)} : math::Vec2{};
}

double LightmapCoordinates::getArea(const graphics3d::MeshData3D& mesh, const math::Mat4& place) {
    double area = 0.0;
    for (std::uint32_t corner = 0; corner + 2 < mesh.getIndexCount(); corner += 3) {
        const math::Vec3 first = mesh.positions[mesh.getCorner(corner)];
        const math::Vec3 across = place.applyVector(mesh.positions[mesh.getCorner(corner + 1)] - first);
        const math::Vec3 down = place.applyVector(mesh.positions[mesh.getCorner(corner + 2)] - first);
        area += math::Vec3::cross(across, down).getLength() * 0.5;
    }

    return area;
}

} // namespace haylen::tools::model
