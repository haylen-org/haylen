#include "haylen/3d/particles/Trail3D.hpp"

#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>

#include "haylen/graphics/Device.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::particles3d {

Trail3D::Trail3D(graphics::Device& device, Options value) {
    validate(value);
    options = std::move(value);
    points.resize(options.maxPoints);

    // Every vertex of the strip exists from the start, and the draw range shows only the segments between live points.
    const graphics3d::MeshData3D strip = makeStrip(options.maxPoints);
    mesh = graphics3d::Mesh3D::create(device, strip, {.dynamic = true, .label = "trail"});
    mesh.setDrawRange(graphics3d::Mesh3D::DrawRange{.firstIndex = 0, .indexCount = 0});
    vertices = strip;
    vertices.indices.clear();
}

void Trail3D::validate(const Options& value) {
    if (value.maxPoints < 2 || value.maxPoints > kMaxPoints) {
        throw std::invalid_argument(std::format("A trail of 3D holds from 2 to {} points.", kMaxPoints));
    }

    const bool finite = std::isfinite(value.lifetime) && std::isfinite(value.minDistance) && std::isfinite(value.startWidth) && std::isfinite(value.endWidth) && std::isfinite(value.tileLength);
    const bool colors = std::isfinite(value.startColor.r) && std::isfinite(value.startColor.g) && std::isfinite(value.startColor.b) && std::isfinite(value.startColor.a) && std::isfinite(value.endColor.r) && std::isfinite(value.endColor.g) && std::isfinite(value.endColor.b) && std::isfinite(value.endColor.a);
    const bool aligned = std::isfinite(value.alignment.x) && std::isfinite(value.alignment.y) && std::isfinite(value.alignment.z) && value.alignment.getLengthSquared() > 0.0F;
    if (!finite || !colors || !aligned || value.lifetime <= 0.0F || value.tileLength <= 0.0F || value.minDistance < 0.0F || value.startWidth < 0.0F || value.endWidth < 0.0F) {
        throw std::invalid_argument("A trail of 3D needs finite numbers and colors, a lifetime and a tile length above 0, a minimum distance and widths of 0 or more and an alignment with a direction.");
    }
}

void Trail3D::setOptions(Options value) {
    validate(value);
    if (value.maxPoints != options.maxPoints) {
        throw std::invalid_argument(std::format("A trail keeps the {} points it was made with.", options.maxPoints));
    }

    options = std::move(value);
}

graphics3d::MeshData3D Trail3D::makeStrip(std::size_t pointCount) {
    graphics3d::MeshData3D data;
    const std::size_t vertexCount = pointCount * 2;
    data.positions.resize(vertexCount);
    data.normals.resize(vertexCount, math::Vec3::up());
    data.tangents.resize(vertexCount, math::Vec4{1.0F, 0.0F, 0.0F, 0.0F});
    data.uv0.resize(vertexCount);
    data.colors.resize(vertexCount, math::Color{1.0F, 1.0F, 1.0F, 1.0F});
    data.indices.reserve((pointCount - 1) * 6);
    for (std::size_t segment = 0; segment + 1 < pointCount; ++segment) {
        const auto first = static_cast<std::uint32_t>(segment * 2);
        data.indices.insert(data.indices.end(), {first, first + 2, first + 1, first + 1, first + 2, first + 3});
    }

    return data;
}

const Trail3D::Point& Trail3D::pointAt(std::size_t index) const noexcept {
    return points[(newest + index) % points.size()];
}

void Trail3D::update(float deltaSeconds, math::Vec3 head) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("The time of an update of a trail of 3D must be a finite number of seconds of 0 or more.");
    }

    if (!std::isfinite(head.x) || !std::isfinite(head.y) || !std::isfinite(head.z)) {
        throw std::invalid_argument("The head of a trail of 3D must be a finite point.");
    }

    for (Point& point : points) {
        point.age += deltaSeconds;
    }

    // The oldest points leave once their life ended, from the tail.
    while (count > 0 && pointAt(count - 1).age >= options.lifetime) {
        --count;
    }

    if (!emitting) {
        return;
    }

    if (count == 0) {
        newest = 0;
        points[newest] = {.position = head, .age = 0.0F};
        count = 1;
        return;
    }

    // The head point follows the moving point, and once it lies past the minimum distance from the point before it, it stays and a new head starts there.
    const math::Vec3 anchor = count >= 2 ? pointAt(1).position : points[newest].position;
    const bool moved = (head - anchor).getLengthSquared() >= options.minDistance * options.minDistance;
    if (count >= 2) {
        points[newest] = {.position = head, .age = 0.0F};
    }

    if (!moved) {
        return;
    }

    newest = (newest + points.size() - 1) % points.size();
    points[newest] = {.position = head, .age = 0.0F};
    count = std::min(count + 1, points.size());
}

void Trail3D::clear() noexcept {
    count = 0;
}

void Trail3D::upload(graphics::Device& device) {
    math::Vec3 lowest{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    math::Vec3 highest = -lowest;
    const math::Vec3 alignment = options.alignment.getNormalized();
    const math::Color start = options.startColor.getLinear();
    const math::Color end = options.endColor.getLinear();
    float travelled = 0.0F;
    for (std::size_t index = 0; index < count; ++index) {
        const Point& point = pointAt(index);
        const std::size_t before = index > 0 ? index - 1 : 0;
        const std::size_t after = std::min(index + 1, count - 1);
        math::Vec3 span = pointAt(before).position - pointAt(after).position;
        if (span.getLengthSquared() == 0.0F && after + 1 < count) {
            span = pointAt(before).position - pointAt(after + 1).position;
        }

        const float spanLength = span.getLength();
        const math::Vec3 along = spanLength > 0.0F ? span / spanLength : math::Vec3::forward();
        if (index > 0) {
            travelled += (pointAt(index - 1).position - point.position).getLength();
        }

        // The width and the color follow the life of each point, so the trail narrows and fades toward its tail as its points age.
        const float life = std::clamp(point.age / options.lifetime, 0.0F, 1.0F);
        const float halfWidth = (options.startWidth + (options.endWidth - options.startWidth) * life) * 0.5F;
        const math::Color color{start.r + (end.r - start.r) * life, start.g + (end.g - start.g) * life, start.b + (end.b - start.b) * life, start.a + (end.a - start.a) * life};
        const float u = options.textureMode == TextureMode::Tile ? travelled / options.tileLength : (count > 1 ? static_cast<float>(index) / static_cast<float>(count - 1) : 0.0F);

        math::Vec3 offset{};
        float expand = halfWidth;
        if (options.facing == Facing::Aligned) {
            const math::Vec3 across = math::Vec3::cross(along, alignment);
            const float acrossLength = across.getLength();
            offset = acrossLength > 0.0F ? across * (halfWidth / acrossLength) : math::Vec3{};
            expand = 0.0F;
        }

        for (std::size_t side = 0; side < 2; ++side) {
            const std::size_t vertex = index * 2 + side;
            const float sign = side == 0 ? -1.0F : 1.0F;
            vertices.positions[vertex] = point.position + offset * sign;
            vertices.normals[vertex] = alignment;
            vertices.tangents[vertex] = {along.x, along.y, along.z, expand};
            vertices.uv0[vertex] = {u, static_cast<float>(side)};
            vertices.colors[vertex] = color;
        }

        lowest = math::Vec3::min(lowest, point.position - math::Vec3{halfWidth, halfWidth, halfWidth});
        highest = math::Vec3::max(highest, point.position + math::Vec3{halfWidth, halfWidth, halfWidth});
    }

    const std::size_t used = count * 2;
    vertices.positions.resize(used);
    vertices.normals.resize(used);
    vertices.tangents.resize(used);
    vertices.uv0.resize(used);
    vertices.colors.resize(used);
    if (used > 0) {
        mesh.updateVertices(device, vertices, 0);
        mesh.setBounds(math::Box3D{lowest, highest});
    }

    const std::size_t segments = count > 1 ? count - 1 : 0;
    mesh.setDrawRange(graphics3d::Mesh3D::DrawRange{.firstIndex = 0, .indexCount = static_cast<std::uint32_t>(segments * 6)});
    vertices.positions.resize(points.size() * 2);
    vertices.normals.resize(points.size() * 2);
    vertices.tangents.resize(points.size() * 2);
    vertices.uv0.resize(points.size() * 2);
    vertices.colors.resize(points.size() * 2);
}

} // namespace haylen::particles3d
