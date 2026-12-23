#include "3d/particles/RibbonMesh3D.hpp"

#include <limits>

#include "haylen/graphics/Device.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::particles3d {

void RibbonMesh3D::reserve(graphics::Device& device, std::size_t ribbons, std::size_t points, Writer writer) {
    if (mesh.isValid() && ribbons == ribbonCount && points == pointCount && writer == madeFor) {
        return;
    }

    ribbonCount = ribbons;
    pointCount = points;
    madeFor = writer;
    resize(ribbons * points * 2);
    data.indices.clear();
    data.indices.reserve(ribbons * (points - 1) * 6);
    for (std::size_t ribbon = 0; ribbon < ribbons; ++ribbon) {
        for (std::size_t point = 0; point + 1 < points; ++point) {
            const auto corner = static_cast<std::uint32_t>((ribbon * points + point) * 2);
            data.indices.insert(data.indices.end(), {corner, corner + 2, corner + 1, corner + 1, corner + 2, corner + 3});
        }
    }

    const bool computed = writer == Writer::Gpu;
    mesh = graphics3d::Mesh3D::create(device, data, {.dynamic = true, .written = computed, .bounds = computed ? std::optional(math::Box3D{}) : std::nullopt, .label = "ribbons"});
    data.indices = {};
    if (computed) {
        data = {};
    }

    clear();
}

void RibbonMesh3D::resize(std::size_t vertices) {
    data.positions.resize(vertices);
    data.normals.resize(vertices, math::Vec3::up());
    data.tangents.resize(vertices, math::Vec4{1.0F, 0.0F, 0.0F, 0.0F});
    data.uv0.resize(vertices);
    data.colors.resize(vertices, math::Color::white());
}

void RibbonMesh3D::clear() noexcept {
    static constexpr float kFar = std::numeric_limits<float>::max();
    box = {.min = {kFar, kFar, kFar}, .max = {-kFar, -kFar, -kFar}};
    first = 0;
    written = 0;
    across.reset();
}

void RibbonMesh3D::start(std::optional<math::Vec3> alignment) noexcept {
    if (written > first) {
        finish();
    }

    if (written > first) {
        fill();
    }

    first = written;
    across = alignment;
}

void RibbonMesh3D::add(const Point& point) {
    resize((written + 1) * 2);
    const math::Color color = point.color.getLinear();
    const float half = point.width * 0.5F;
    for (std::size_t side = 0; side < 2; ++side) {
        const std::size_t vertex = written * 2 + side;
        data.positions[vertex] = point.position;
        data.tangents[vertex].w = half;
        data.uv0[vertex] = {point.along, static_cast<float>(side)};
        data.colors[vertex] = color;
    }

    const math::Vec3 reach{half, half, half};
    box.min = math::Vec3::min(box.min, point.position - reach);
    box.max = math::Vec3::max(box.max, point.position + reach);
    ++written;
}

// The way from the point behind to the point ahead, which skips the points that lie on this one.
math::Vec3 RibbonMesh3D::getDirection(std::size_t point) const noexcept {
    const std::size_t last = written - 1;
    const math::Vec3 here = data.positions[point * 2];
    std::size_t before = point > first ? point - 1 : point;
    std::size_t after = point < last ? point + 1 : point;
    while (before > first && data.positions[before * 2] == here) {
        --before;
    }

    while (after < last && data.positions[after * 2] == here) {
        ++after;
    }

    const math::Vec3 way = data.positions[before * 2] - data.positions[after * 2];
    const float length = way.getLength();
    return length > 0.0F ? way / length : math::Vec3::forward();
}

void RibbonMesh3D::finish() {
    if (written - first < 2) {
        written = first;
        return;
    }

    for (std::size_t point = first; point < written; ++point) {
        const math::Vec3 along = getDirection(point);
        for (std::size_t side = 0; side < 2; ++side) {
            const std::size_t vertex = point * 2 + side;
            data.tangents[vertex] = {along.x, along.y, along.z, data.tangents[vertex].w};
            data.normals[vertex] = across.value_or(math::Vec3::up());
        }
    }

    if (!across) {
        return;
    }

    // A ribbon that lies across its alignment comes with its sides in place and a half width of 0, which the shader leaves as they are.
    for (std::size_t point = first; point < written; ++point) {
        const math::Vec4 tangent = data.tangents[point * 2];
        const math::Vec3 aside = math::Vec3::cross({tangent.x, tangent.y, tangent.z}, *across);
        const float length = aside.getLength();
        const math::Vec3 offset = length > 0.0F ? aside * (tangent.w / length) : math::Vec3{};
        data.positions[point * 2] -= offset;
        data.positions[point * 2 + 1] += offset;
        data.tangents[point * 2].w = 0.0F;
        data.tangents[point * 2 + 1].w = 0.0F;
    }
}

void RibbonMesh3D::fill() {
    const std::size_t last = written - 1;
    const std::size_t end = first + pointCount;
    resize(end * 2);
    for (std::size_t vertex = written * 2; vertex < end * 2; ++vertex) {
        const std::size_t source = last * 2 + vertex % 2;
        data.positions[vertex] = data.positions[source];
        data.normals[vertex] = data.normals[source];
        data.tangents[vertex] = data.tangents[source];
        data.uv0[vertex] = data.uv0[source];
        data.colors[vertex] = data.colors[source];
    }

    written = end;
}

void RibbonMesh3D::showWritten(std::size_t ribbons, const math::Box3D& bounds) {
    empty = ribbons == 0;
    mesh.setDrawRange(graphics3d::Mesh3D::DrawRange{.firstIndex = 0, .indexCount = static_cast<std::uint32_t>(ribbons * (pointCount - 1) * 6)});
    if (!empty) {
        mesh.markWritten();
        mesh.setBounds(bounds);
    }
}

void RibbonMesh3D::upload(graphics::Device& device) {
    if (written > first) {
        finish();
    }

    empty = written == 0;
    if (empty) {
        mesh.setDrawRange(graphics3d::Mesh3D::DrawRange{.firstIndex = 0, .indexCount = 0});
        return;
    }

    // The whole ribbons draw all their segments, and the last one only those between its own points.
    resize(written * 2);
    const std::size_t whole = written / pointCount;
    const std::size_t rest = written % pointCount;
    const std::size_t segments = whole * (pointCount - 1) + (rest > 0 ? rest - 1 : 0);
    mesh.updateVertices(device, data, 0);
    mesh.setBounds(box);
    mesh.setDrawRange(graphics3d::Mesh3D::DrawRange{.firstIndex = 0, .indexCount = static_cast<std::uint32_t>(segments * 6)});
}

} // namespace haylen::particles3d
