#include "3d/graphics/GuiPanelShape3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

GuiPanelShape3D::GuiPanelShape3D(math::Vec2 panelSize, float curveRadius) : size(panelSize), radius(curveRadius) {
    check(size, radius);
}

void GuiPanelShape3D::check(math::Vec2 size, float radius) {
    if (!size.isFinite() || !(size.x > 0.0F) || !(size.y > 0.0F)) {
        throw std::invalid_argument("The size of a panel of the world must be two finite numbers of meters above 0.");
    }

    if (!std::isfinite(radius) || (radius != 0.0F && size.x > std::abs(radius) * math::Math::kTau)) {
        throw std::invalid_argument("The radius of a panel of the world must be a finite number of meters, 0 for a flat panel, whose whole turn is at least as long as the width of the panel.");
    }
}

math::Vec3 GuiPanelShape3D::getPoint(math::Vec2 place) const noexcept {
    const float x = place.x - 0.5F * size.x;
    const float y = 0.5F * size.y - place.y;
    if (radius == 0.0F) {
        return {x, y, 0.0F};
    }

    const float angle = x / radius;
    return {radius * std::sin(angle), y, radius - radius * std::cos(angle)};
}

math::Vec3 GuiPanelShape3D::getNormal(math::Vec2 place) const noexcept {
    if (radius == 0.0F) {
        return {0.0F, 0.0F, 1.0F};
    }

    const float angle = (place.x - 0.5F * size.x) / radius;
    return {-std::sin(angle), 0.0F, std::cos(angle)};
}

// A ray meets the front where it runs against the normal, which happens once on a plane and at most once on a cylinder.
std::optional<math::Vec2> GuiPanelShape3D::findPlace(const math::Ray3D& ray, bool unbounded) const noexcept {
    const math::Vec3 from = ray.origin;
    const math::Vec3 along = ray.direction;
    float across = 0.0F;
    float distance = 0.0F;
    if (radius == 0.0F) {
        if (!(along.z < 0.0F)) {
            return std::nullopt;
        }

        distance = -from.z / along.z;
        across = from.x + along.x * distance;
    } else {
        const float depth = from.z - radius;
        const float a = along.x * along.x + along.z * along.z;
        const float b = from.x * along.x + depth * along.z;
        const float c = from.x * from.x + depth * depth - radius * radius;
        const float root = b * b - a * c;
        if (!(a > 0.0F) || !(root >= 0.0F)) {
            return std::nullopt;
        }

        // The front is the inside of a cylinder that bends toward the viewer, which a ray meets as it leaves it, and the outside of the other.
        distance = (radius > 0.0F ? -b + std::sqrt(root) : -b - std::sqrt(root)) / a;
        const float side = (from.x + along.x * distance) / radius;
        const float toward = -(depth + along.z * distance) / radius;
        across = radius * std::atan2(side, toward);
    }

    const math::Vec2 place{across + 0.5F * size.x, 0.5F * size.y - (from.y + along.y * distance)};
    if (!(distance >= 0.0F) || !place.isFinite()) {
        return std::nullopt;
    }

    const bool inside = place.x >= 0.0F && place.y >= 0.0F && place.x <= size.x && place.y <= size.y;
    return inside || unbounded ? std::optional(place) : std::nullopt;
}

int GuiPanelShape3D::getSegments() const noexcept {
    return radius == 0.0F ? 1 : std::max(1, static_cast<int>(std::ceil(size.x / std::abs(radius) / kSegmentAngle)));
}

MeshData3D GuiPanelShape3D::makeMesh() const {
    const int segments = getSegments();
    MeshData3D mesh;
    for (int column = 0; column <= segments; ++column) {
        const float share = static_cast<float>(column) / static_cast<float>(segments);
        for (const float down : {0.0F, 1.0F}) {
            const math::Vec2 place{share * size.x, down * size.y};
            mesh.positions.push_back(getPoint(place));
            mesh.normals.push_back(getNormal(place));
            mesh.uv0.push_back({share, down});
        }
    }

    for (int column = 0; column < segments; ++column) {
        const auto top = static_cast<std::uint32_t>(column * 2);
        mesh.indices.insert(mesh.indices.end(), {top + 1, top + 3, top + 2, top + 1, top + 2, top});
    }

    return mesh;
}

float GuiPanelShape3D::getSide(math::Vec4 corner, std::size_t side, float nearest) noexcept {
    switch (side) {
    case 0:
        return corner.w - nearest;
    case 1:
        return corner.w + corner.x;
    case 2:
        return corner.w - corner.x;
    case 3:
        return corner.w + corner.y;
    default:
        return corner.w - corner.y;
    }
}

GuiPanelShape3D::Outline GuiPanelShape3D::clip(const Outline& outline, std::size_t side, float nearest) noexcept {
    Outline kept;
    for (std::size_t index = 0; index < outline.count; ++index) {
        const math::Vec4 from = outline.corners[index];
        const math::Vec4 to = outline.corners[(index + 1) % outline.count];
        const float before = getSide(from, side, nearest);
        const float after = getSide(to, side, nearest);
        if (before >= 0.0F) {
            kept.corners[kept.count++] = from;
        }

        if ((before >= 0.0F) != (after >= 0.0F)) {
            const float share = before / (before - after);
            kept.corners[kept.count++] = {from.x + (to.x - from.x) * share, from.y + (to.y - from.y) * share, from.z + (to.z - from.z) * share, from.w + (to.w - from.w) * share};
        }
    }

    return kept;
}

// The nearest point that the view shows is a corner of what the sides of the view leave of a stretch, since the distance changes evenly along a plane. The rows of the matrix give how far a meter along any direction moves a point across the view, whose longest is the size of a meter that faces the view.
std::optional<float> GuiPanelShape3D::measure(const math::Mat4& matrix, math::Vec2 pixels, float nearest) const noexcept {
    const std::array<float, 16>& values = matrix.values;
    const float wide = math::Vec3{values[0], values[4], values[8]}.getLength() * 0.5F * pixels.x;
    const float high = math::Vec3{values[1], values[5], values[9]}.getLength() * 0.5F * pixels.y;
    const int segments = getSegments();
    std::optional<float> closest{};
    for (int column = 0; column < segments; ++column) {
        const float left = size.x * static_cast<float>(column) / static_cast<float>(segments);
        const float right = size.x * static_cast<float>(column + 1) / static_cast<float>(segments);
        Outline outline;
        for (const math::Vec2 place : {math::Vec2{left, 0.0F}, math::Vec2{left, size.y}, math::Vec2{right, size.y}, math::Vec2{right, 0.0F}}) {
            const math::Vec3 point = getPoint(place);
            outline.corners[outline.count++] = matrix * math::Vec4{point.x, point.y, point.z, 1.0F};
        }

        for (std::size_t side = 0; side < kSides && outline.count > 0; ++side) {
            outline = clip(outline, side, nearest);
        }

        for (std::size_t index = 0; index < outline.count; ++index) {
            closest = std::min(closest.value_or(outline.corners[index].w), outline.corners[index].w);
        }
    }

    return closest ? std::optional(std::max(wide, high) / *closest) : std::nullopt;
}

} // namespace haylen::graphics3d
