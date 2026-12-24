#include "haylen/3d/graphics/Primitives3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <functional>
#include <map>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/text/Outlines.hpp"

namespace haylen::graphics3d {

class Primitives3D::Grid final {
  public:
    // A point of the grid: its position, its normal and its texture coordinates.
    struct Point {
        math::Vec3 position{};
        math::Vec3 normal{};
        math::Vec2 uv{};
    };

    Grid(MeshData3D& target, int gridColumns, int gridRows) : mesh(target), columns(gridColumns), rows(gridRows), first(static_cast<std::uint32_t>(target.positions.size())) {}

    // Appends the points of the grid, `columns + 1` in each row from the row of `v` = 0, with the normals of the points or, when `normals` is false, no normals, and the triangles of each cell.
    template <typename Function> void build(const Function& pointAt, bool normals) {
        for (int row = 0; row <= rows; ++row) {
            for (int column = 0; column <= columns; ++column) {
                const Point point = pointAt(column, row);
                mesh.positions.push_back(point.position);
                mesh.uv0.push_back(point.uv);
                if (normals) {
                    mesh.normals.push_back(point.normal);
                }
            }
        }

        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < columns; ++column) {
                const std::uint32_t a = at(column, row);
                const std::uint32_t b = at(column + 1, row);
                const std::uint32_t c = at(column + 1, row + 1);
                const std::uint32_t d = at(column, row + 1);
                addTriangle(a, b, c);
                addTriangle(a, c, d);
            }
        }
    }

  private:
    [[nodiscard]] std::uint32_t at(int column, int row) const noexcept {
        return first + static_cast<std::uint32_t>(row * (columns + 1) + column);
    }

    // A triangle whose corners meet at one point has no area, as the cells at the poles of a sphere have on one side.
    void addTriangle(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        const std::vector<math::Vec3>& positions = mesh.positions;
        if (positions[a] == positions[b] || positions[b] == positions[c] || positions[a] == positions[c]) {
            return;
        }

        mesh.indices.insert(mesh.indices.end(), {a, b, c});
    }

    MeshData3D& mesh;
    int columns;
    int rows;
    std::uint32_t first;
};

void Primitives3D::checkSize(float value, const char* what) {
    if (!(std::isfinite(value) && value > 0.0F)) {
        throw std::invalid_argument(std::format("The {} of a primitive must be a finite number above 0.", what));
    }
}

void Primitives3D::checkSegments(int value, int least, const char* what) {
    if (value < least) {
        throw std::invalid_argument(std::format("A primitive needs {} or more {}, but it has {}.", least, what, value));
    }

    if (static_cast<std::size_t>(value) > kMaxVertices) {
        throw std::invalid_argument(std::format("A primitive takes at most {} {}, but it has {}.", kMaxVertices, what, value));
    }
}

void Primitives3D::checkVertices(std::uint64_t count, const char* what) {
    if (count > kMaxVertices) {
        throw std::invalid_argument(std::format("A {} of {} vertices passes the most of {} that a primitive makes. Ask for fewer segments.", what, count, kMaxVertices));
    }
}

void Primitives3D::checkOutlines(std::span<const std::vector<math::Vec2>> outlines, const char* what) {
    if (outlines.empty()) {
        throw std::invalid_argument(std::format("A {} needs one outline or more.", what));
    }

    for (const std::vector<math::Vec2>& outline : outlines) {
        if (outline.size() < 3) {
            throw std::invalid_argument(std::format("Each outline of a {} needs 3 points or more, but one has {}.", what, outline.size()));
        }

        for (const math::Vec2 point : outline) {
            if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
                throw std::invalid_argument(std::format("An outline of a {} holds a point that is not finite.", what));
            }
        }
    }
}

void Primitives3D::finish(MeshData3D& mesh, bool tangents) {
    mesh.recomputeBounds();
    if (tangents) {
        mesh.generateTangents();
    }
}

// Closes a ring of points with triangles around its center, which face along the normal, or against it when reversed.
void Primitives3D::appendFan(MeshData3D& mesh, std::span<const math::Vec3> points, math::Vec3 center, math::Vec3 normal, bool reversed) {
    const auto first = static_cast<std::uint32_t>(mesh.positions.size());
    const math::Vec3 facing = reversed ? -normal : normal;
    math::Vec3 radius{};
    for (const math::Vec3 point : points) {
        radius = (point - center).getLengthSquared() > radius.getLengthSquared() ? point - center : radius;
    }

    // The texture of a cap fills the square around it, its right along the first axis of the cap.
    const float extent = std::max(radius.getLength(), 1e-6F);
    const math::Vec3 right = radius.isZero() ? math::Vec3::right() : radius / extent;
    const math::Vec3 up = math::Vec3::cross(facing, right);
    // clang-format off
    const auto uvOf = [&](math::Vec3 point) {
        const math::Vec3 offset = point - center;
        return math::Vec2{0.5F + math::Vec3::dot(offset, right) / (2.0F * extent), 0.5F - math::Vec3::dot(offset, up) / (2.0F * extent)};
    };
    // clang-format on

    mesh.positions.push_back(center);
    mesh.normals.push_back(facing);
    mesh.uv0.push_back(uvOf(center));
    for (const math::Vec3 point : points) {
        mesh.positions.push_back(point);
        mesh.normals.push_back(facing);
        mesh.uv0.push_back(uvOf(point));
    }

    for (std::uint32_t index = 0; index + 1 < points.size(); ++index) {
        const std::uint32_t a = first + 1 + index;
        const std::uint32_t b = first + 2 + index;
        if (mesh.positions[a] == mesh.positions[b]) {
            continue;
        }

        if (reversed) {
            mesh.indices.insert(mesh.indices.end(), {first, b, a});
        } else {
            mesh.indices.insert(mesh.indices.end(), {first, a, b});
        }
    }
}

// Fills a shape of outlines that the nonzero rule fills, each point placed in 3D by the function, with triangles that face along the normal, or against it when reversed, and texture coordinates in meters.
void Primitives3D::appendCap(MeshData3D& mesh, std::span<const std::vector<math::Vec2>> outlines, const std::function<math::Vec3(math::Vec2)>& place, math::Vec3 normal, bool reversed) {
    const std::vector<std::uint32_t> triangles = math::Geometry2D::triangulate(outlines);
    const auto first = static_cast<std::uint32_t>(mesh.positions.size());
    for (const std::vector<math::Vec2>& outline : outlines) {
        for (const math::Vec2 point : outline) {
            mesh.positions.push_back(place(point));
            mesh.normals.push_back(reversed ? -normal : normal);
            mesh.uv0.push_back({reversed ? -point.x : point.x, -point.y});
        }
    }

    for (std::size_t corner = 0; corner + 2 < triangles.size(); corner += 3) {
        if (reversed) {
            mesh.indices.insert(mesh.indices.end(), {first + triangles[corner], first + triangles[corner + 2], first + triangles[corner + 1]});
        } else {
            mesh.indices.insert(mesh.indices.end(), {first + triangles[corner], first + triangles[corner + 1], first + triangles[corner + 2]});
        }
    }
}

// Outlines that a person draws clockwise turn around, so the outer outlines run counter-clockwise and the holes clockwise.
std::vector<std::vector<math::Vec2>> Primitives3D::orientOutlines(std::span<const std::vector<math::Vec2>> outlines) {
    float area = 0.0F;
    for (const std::vector<math::Vec2>& outline : outlines) {
        for (std::size_t point = 0; point < outline.size(); ++point) {
            const math::Vec2 from = outline[point];
            const math::Vec2 to = outline[(point + 1) % outline.size()];
            area += from.x * to.y - to.x * from.y;
        }
    }

    if (std::abs(area) <= 1e-12F) {
        throw std::invalid_argument("The outlines of a shape enclose no area.");
    }

    std::vector<std::vector<math::Vec2>> oriented(outlines.begin(), outlines.end());
    if (area < 0.0F) {
        for (std::vector<math::Vec2>& outline : oriented) {
            std::ranges::reverse(outline);
        }
    }

    return oriented;
}

// Moves every point of an outline into the shape along the bisector of its corner, which runs counter-clockwise around the solid side, so each edge lies the inset away from where it was.
std::vector<math::Vec2> Primitives3D::insetOutline(std::span<const math::Vec2> outline, float inset) {
    std::vector<math::Vec2> moved(outline.size());
    for (std::size_t point = 0; point < outline.size(); ++point) {
        const math::Vec2 previous = outline[(point + outline.size() - 1) % outline.size()];
        const math::Vec2 current = outline[point];
        const math::Vec2 next = outline[(point + 1) % outline.size()];
        const math::Vec2 in = (current - previous).getNormalized();
        const math::Vec2 out = (next - current).getNormalized();
        const math::Vec2 inward = (math::Vec2{-in.y, in.x} + math::Vec2{-out.y, out.x});
        const float length = inward.getLength();
        if (length <= 1e-6F) {
            moved[point] = current + math::Vec2{-in.y, in.x} * inset;
            continue;
        }

        // The bisector reaches the inset of both edges at the inset over the cosine of half the corner, bounded so a sharp corner never shoots far.
        const math::Vec2 bisector = inward / length;
        const float cosine = std::max(math::Vec2::dot(bisector, math::Vec2{-in.y, in.x}), 0.25F);
        moved[point] = current + bisector * (inset / cosine);
    }

    return moved;
}

MeshData3D Primitives3D::box(const BoxOptions& options) {
    checkSize(options.size.x, "width");
    checkSize(options.size.y, "height");
    checkSize(options.size.z, "depth");
    checkSegments(options.widthSegments, 1, "segments along the width");
    checkSegments(options.heightSegments, 1, "segments along the height");
    checkSegments(options.depthSegments, 1, "segments along the depth");
    const std::uint64_t width = static_cast<std::uint64_t>(options.widthSegments) + 1;
    const std::uint64_t height = static_cast<std::uint64_t>(options.heightSegments) + 1;
    const std::uint64_t depth = static_cast<std::uint64_t>(options.depthSegments) + 1;
    checkVertices(2 * (width * height + width * depth + height * depth), "box");

    // Each face runs `u` and `v` along two axes whose cross product points out of the box.
    struct Face {
        math::Vec3 normal;
        math::Vec3 uAxis;
        math::Vec3 vAxis;
        int uSegments;
        int vSegments;
    };

    const math::Vec3 half = options.size * 0.5F;
    const std::array<Face, 6> faces{{
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}, options.depthSegments, options.heightSegments},
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}, options.depthSegments, options.heightSegments},
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}, options.widthSegments, options.depthSegments},
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}, options.widthSegments, options.depthSegments},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}, options.widthSegments, options.heightSegments},
        {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}, options.widthSegments, options.heightSegments},
    }};

    MeshData3D mesh;
    for (const Face& face : faces) {
        // A face that looks into the box runs `u` the other way, so its triangles turn around with it.
        const math::Vec3 uAxis = options.inward ? -face.uAxis : face.uAxis;
        const math::Vec3 normal = options.inward ? -face.normal : face.normal;
        const float uLength = math::Vec3::dot(math::Vec3{std::abs(uAxis.x), std::abs(uAxis.y), std::abs(uAxis.z)}, options.size);
        const float vLength = math::Vec3::dot(math::Vec3{std::abs(face.vAxis.x), std::abs(face.vAxis.y), std::abs(face.vAxis.z)}, options.size);
        const math::Vec3 center = face.normal * math::Vec3::dot(math::Vec3{std::abs(face.normal.x), std::abs(face.normal.y), std::abs(face.normal.z)}, half);
        // clang-format off
        Grid(mesh, face.uSegments, face.vSegments).build([&](int column, int row) {
            const float u = static_cast<float>(column) / static_cast<float>(face.uSegments);
            const float v = static_cast<float>(row) / static_cast<float>(face.vSegments);
            const math::Vec3 position = center + uAxis * ((u - 0.5F) * uLength) + face.vAxis * ((v - 0.5F) * vLength);
            return Grid::Point{.position = position, .normal = normal, .uv = {u, 1.0F - v}};
        }, true);
        // clang-format on
    }

    finish(mesh, options.tangents);
    return mesh;
}

// Each face is a grid whose coordinates crowd into the rounded edges, and each point moves onto the sphere of the radius around the nearest point of the inner box, whose normal it takes.
MeshData3D Primitives3D::roundedBox(const RoundedBoxOptions& options) {
    checkSize(options.size.x, "width");
    checkSize(options.size.y, "height");
    checkSize(options.size.z, "depth");
    checkSegments(options.segments, 1, "segments on each rounded edge");
    const math::Vec3 half = options.size * 0.5F;
    const float smallest = std::min({half.x, half.y, half.z});
    if (!(std::isfinite(options.radius) && options.radius > 0.0F && options.radius <= smallest)) {
        throw std::invalid_argument(std::format("The radius of a rounded box must be above 0 and at most {}, half of its smallest side.", smallest));
    }

    const auto cells = static_cast<std::uint64_t>(2 * options.segments + 1) + 1;
    checkVertices(6 * cells * cells, "rounded box");

    // clang-format off
    // The coordinates along one axis from 0 to 1: the rounded part, the flat middle and the other rounded part.
    const auto coordinatesOf = [&options](float halfSize) {
        std::vector<float> values;
        const float inner = halfSize - options.radius;
        for (int step = 0; step <= options.segments; ++step) {
            const float angle = static_cast<float>(step) / static_cast<float>(options.segments) * math::Math::kHalfPi;
            values.push_back(-inner - options.radius * math::Math::cos(angle));
        }

        for (int step = inner > 0.0F ? 0 : 1; step <= options.segments; ++step) {
            const float angle = static_cast<float>(step) / static_cast<float>(options.segments) * math::Math::kHalfPi;
            values.push_back(inner + options.radius * math::Math::sin(angle));
        }

        return values;
    };
    // clang-format on

    const std::array<std::vector<float>, 3> axes{coordinatesOf(half.x), coordinatesOf(half.y), coordinatesOf(half.z)};
    const std::array<float, 3> halves{half.x, half.y, half.z};
    const math::Vec3 inner = half - math::Vec3{options.radius, options.radius, options.radius};

    // The axes of each face by their index: the normal with its sign, `u` with its sign and `v` with its sign, whose `u` crossed with `v` points out.
    struct Face {
        std::size_t normalAxis;
        float normalSign;
        std::size_t uAxis;
        float uSign;
        std::size_t vAxis;
        float vSign;
    };

    constexpr std::array<Face, 6> kFaces{{{0, 1.0F, 2, -1.0F, 1, 1.0F}, {0, -1.0F, 2, 1.0F, 1, 1.0F}, {1, 1.0F, 0, 1.0F, 2, -1.0F}, {1, -1.0F, 0, 1.0F, 2, 1.0F}, {2, 1.0F, 0, 1.0F, 1, 1.0F}, {2, -1.0F, 0, -1.0F, 1, 1.0F}}};
    MeshData3D mesh;
    for (const Face& face : kFaces) {
        const std::vector<float>& us = axes[face.uAxis];
        const std::vector<float>& vs = axes[face.vAxis];
        const auto columns = static_cast<int>(us.size()) - 1;
        const auto rows = static_cast<int>(vs.size()) - 1;
        // clang-format off
        Grid(mesh, columns, rows).build([&](int column, int row) {
            std::array<float, 3> place{};
            place[face.normalAxis] = face.normalSign * halves[face.normalAxis];
            place[face.uAxis] = face.uSign * us[static_cast<std::size_t>(column)];
            place[face.vAxis] = face.vSign * vs[static_cast<std::size_t>(row)];
            const math::Vec3 point{place[0], place[1], place[2]};
            const math::Vec3 core{std::clamp(point.x, -inner.x, inner.x), std::clamp(point.y, -inner.y, inner.y), std::clamp(point.z, -inner.z, inner.z)};
            const math::Vec3 normal = (point - core).getNormalized();
            const float uShare = static_cast<float>(column) / static_cast<float>(columns);
            const float vShare = static_cast<float>(row) / static_cast<float>(rows);
            return Grid::Point{.position = core + normal * options.radius, .normal = normal, .uv = {uShare, 1.0F - vShare}};
        }, true);
        // clang-format on
    }

    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::sphere(const SphereOptions& options) {
    checkSize(options.radius, "radius");
    checkSegments(options.widthSegments, 3, "segments around");
    checkSegments(options.heightSegments, 2, "segments from pole to pole");
    checkSize(options.arc, "arc");
    checkVertices(static_cast<std::uint64_t>(options.widthSegments + 1) * static_cast<std::uint64_t>(options.heightSegments + 1), "sphere");

    // The longitude runs east around `+y` over the arc centered on `-z`, from `+z` for a whole sphere, or west from the other end of the arc for a sphere whose faces look in, so its triangles turn around with it, and the latitude runs from the south pole up to the north pole.
    const float arc = std::min(options.arc, math::Math::kTau);
    const float start = options.inward ? math::Math::kPi + arc * 0.5F : math::Math::kPi - arc * 0.5F;
    const float direction = options.inward ? -1.0F : 1.0F;
    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.widthSegments, options.heightSegments).build([&options, start, direction](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(options.widthSegments);
        const float v = static_cast<float>(row) / static_cast<float>(options.heightSegments);
        const float longitude = start + direction * arcAngle(0.0F, options.arc, column, options.widthSegments);
        const float latitude = (v - 0.5F) * math::Math::kPi;
        // The poles take exact points, so the cells around them share them and close without a crack.
        const bool pole = row == 0 || row == options.heightSegments;
        const math::Vec3 outward = pole ? math::Vec3{0.0F, row == 0 ? -1.0F : 1.0F, 0.0F} : math::Vec3{math::Math::cos(latitude) * math::Math::sin(longitude), math::Math::sin(latitude), math::Math::cos(latitude) * math::Math::cos(longitude)};
        return Grid::Point{.position = outward * options.radius, .normal = options.inward ? -outward : outward, .uv = {u, 1.0F - v}};
    }, true);
    // clang-format on
    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::icosphere(const IcosphereOptions& options) {
    checkSegments(options.subdivisions, 0, "subdivisions");
    return solid(icosahedronSolid(), options.radius, options.subdivisions, true, options.tangents);
}

// A capsule is the outline of a half circle, a straight side and another half circle turned around `y`.
MeshData3D Primitives3D::capsule(const CapsuleOptions& options) {
    checkSize(options.radius, "radius");
    checkSize(options.height, "height");
    checkSegments(options.radialSegments, 3, "segments around");
    checkSegments(options.capSegments, 1, "segments on each end");
    checkSegments(options.heightSegments, 1, "segments along the side");
    if (options.height < 2.0F * options.radius) {
        throw std::invalid_argument("The height of a capsule must be at least twice its radius, since it holds both of its ends.");
    }

    const int rows = 2 * options.capSegments + options.heightSegments;
    checkVertices(static_cast<std::uint64_t>(options.radialSegments + 1) * static_cast<std::uint64_t>(rows + 1), "capsule");
    const float middle = options.height * 0.5F - options.radius;

    // clang-format off
    // The point and normal of the outline at a row, from the south pole up.
    const auto outlineAt = [&options, middle](int row) {
        if (row <= options.capSegments) {
            const float angle = -math::Math::kHalfPi + static_cast<float>(row) / static_cast<float>(options.capSegments) * math::Math::kHalfPi;
            const math::Vec2 normal{math::Math::cos(angle), math::Math::sin(angle)};
            return std::pair{math::Vec2{normal.x * options.radius, normal.y * options.radius - middle}, normal};
        }

        if (row < options.capSegments + options.heightSegments) {
            const float share = static_cast<float>(row - options.capSegments) / static_cast<float>(options.heightSegments);
            return std::pair{math::Vec2{options.radius, -middle + share * 2.0F * middle}, math::Vec2{1.0F, 0.0F}};
        }

        const float angle = static_cast<float>(row - options.capSegments - options.heightSegments) / static_cast<float>(options.capSegments) * math::Math::kHalfPi;
        const math::Vec2 normal{math::Math::cos(angle), math::Math::sin(angle)};
        return std::pair{math::Vec2{normal.x * options.radius, normal.y * options.radius + middle}, normal};
    };
    // clang-format on

    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.radialSegments, rows).build([&](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(options.radialSegments);
        const float angle = arcAngle(0.0F, math::Math::kTau, column, options.radialSegments);
        const auto [point, normal] = outlineAt(row);
        const bool pole = row == 0 || row == rows;
        const float radial = pole ? 0.0F : point.x;
        const float v = (point.y + options.height * 0.5F) / options.height;
        return Grid::Point{.position = {radial * math::Math::sin(angle), point.y, radial * math::Math::cos(angle)}, .normal = pole ? math::Vec3{0.0F, normal.y, 0.0F} : math::Vec3{normal.x * math::Math::sin(angle), normal.y, normal.x * math::Math::cos(angle)}, .uv = {u, 1.0F - v}};
    }, true);
    // clang-format on
    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::cylinder(const CylinderOptions& options) {
    checkSize(options.height, "height");
    if (!(std::isfinite(options.topRadius) && std::isfinite(options.bottomRadius) && options.topRadius >= 0.0F && options.bottomRadius >= 0.0F && options.topRadius + options.bottomRadius > 0.0F)) {
        throw std::invalid_argument("The radii of a cylinder must be finite numbers of 0 or more, and one of them above 0.");
    }

    checkSegments(options.radialSegments, 3, "segments around");
    checkSegments(options.heightSegments, 1, "segments along the side");
    checkVertices(static_cast<std::uint64_t>(options.radialSegments + 1) * static_cast<std::uint64_t>(options.heightSegments + 3), "cylinder");
    const float half = options.height * 0.5F;
    const float slope = (options.bottomRadius - options.topRadius) / options.height;

    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.radialSegments, options.heightSegments).build([&](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(options.radialSegments);
        const float v = static_cast<float>(row) / static_cast<float>(options.heightSegments);
        const float angle = arcAngle(0.0F, math::Math::kTau, column, options.radialSegments);
        const float radius = math::Math::lerp(options.bottomRadius, options.topRadius, v);
        const math::Vec3 normal = math::Vec3{math::Math::sin(angle), slope, math::Math::cos(angle)}.getNormalized();
        return Grid::Point{.position = {radius * math::Math::sin(angle), -half + v * options.height, radius * math::Math::cos(angle)}, .normal = normal, .uv = {u, 1.0F - v}};
    }, true);
    // clang-format on

    if (options.capped) {
        for (const bool top : {false, true}) {
            const float radius = top ? options.topRadius : options.bottomRadius;
            if (radius <= 0.0F) {
                continue;
            }

            std::vector<math::Vec3> ring;
            for (int column = 0; column <= options.radialSegments; ++column) {
                const float angle = arcAngle(0.0F, math::Math::kTau, column, options.radialSegments);
                ring.push_back({radius * math::Math::sin(angle), top ? half : -half, radius * math::Math::cos(angle)});
            }

            appendFan(mesh, ring, {0.0F, top ? half : -half, 0.0F}, math::Vec3::up(), !top);
        }
    }

    finish(mesh, options.tangents);
    return mesh;
}

// The sides of a prism stay flat, so each side and each end takes normals of its own.
MeshData3D Primitives3D::prism(const PrismOptions& options) {
    checkSegments(options.sides, 3, "sides");
    MeshData3D mesh = cylinder({.topRadius = options.radius, .bottomRadius = options.radius, .height = options.height, .radialSegments = options.sides, .heightSegments = 1, .capped = true, .tangents = false});
    mesh.generateNormals(math::Math::kPi / static_cast<float>(options.sides));
    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::plane(const PlaneOptions& options) {
    checkSize(options.size.x, "width");
    checkSize(options.size.y, "depth");
    checkSegments(options.widthSegments, 1, "segments along the width");
    checkSegments(options.depthSegments, 1, "segments along the depth");
    checkVertices(static_cast<std::uint64_t>(options.widthSegments + 1) * static_cast<std::uint64_t>(options.depthSegments + 1), "plane");

    // The grid runs `u` along `+x` and `v` toward `-z`, so it faces `+y`.
    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.widthSegments, options.depthSegments).build([&options](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(options.widthSegments);
        const float v = static_cast<float>(row) / static_cast<float>(options.depthSegments);
        return Grid::Point{.position = {(u - 0.5F) * options.size.x, 0.0F, (0.5F - v) * options.size.y}, .normal = math::Vec3::up(), .uv = {u, 1.0F - v}};
    }, true);
    // clang-format on
    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::quad(const QuadOptions& options) {
    checkSize(options.size.x, "width");
    checkSize(options.size.y, "height");
    MeshData3D mesh;
    // clang-format off
    Grid(mesh, 1, 1).build([&options](int column, int row) {
        const auto u = static_cast<float>(column);
        const auto v = static_cast<float>(row);
        return Grid::Point{.position = {(u - 0.5F) * options.size.x, (v - 0.5F) * options.size.y, 0.0F}, .normal = {0.0F, 0.0F, 1.0F}, .uv = {u, 1.0F - v}};
    }, true);
    // clang-format on
    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::ring(const RingOptions& options) {
    checkSize(options.outerRadius, "outer radius");
    if (!(std::isfinite(options.innerRadius) && options.innerRadius >= 0.0F && options.innerRadius < options.outerRadius)) {
        throw std::invalid_argument("The inner radius of a ring must be a finite number of 0 or more below its outer radius.");
    }

    checkSize(options.thetaLength, "arc");
    if (!std::isfinite(options.thetaStart)) {
        throw std::invalid_argument("The start of the arc of a ring must be a finite number.");
    }

    checkSegments(options.thetaSegments, 3, "segments around");
    checkSegments(options.radialSegments, 1, "segments across");
    checkVertices(static_cast<std::uint64_t>(options.thetaSegments + 1) * static_cast<std::uint64_t>(options.radialSegments + 1), "ring");

    // The grid runs `u` around `+y` and `v` from the outer edge in, so it faces `+y`, and the texture spans the square around the ring.
    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.thetaSegments, options.radialSegments).build([&options](int column, int row) {
        const float angle = arcAngle(options.thetaStart, options.thetaLength, column, options.thetaSegments);
        const float radius = math::Math::lerp(options.outerRadius, options.innerRadius, static_cast<float>(row) / static_cast<float>(options.radialSegments));
        const math::Vec3 position{radius * math::Math::sin(angle), 0.0F, radius * math::Math::cos(angle)};
        const math::Vec2 uv{0.5F + position.x / (2.0F * options.outerRadius), 0.5F + position.z / (2.0F * options.outerRadius)};
        return Grid::Point{.position = position, .normal = math::Vec3::up(), .uv = uv};
    }, true);
    // clang-format on
    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::torus(const TorusOptions& options) {
    checkSize(options.radius, "radius");
    checkSize(options.tube, "tube radius");
    checkSize(options.arc, "arc");
    checkSegments(options.radialSegments, 3, "segments around the tube");
    checkSegments(options.tubularSegments, 3, "segments along the tube");
    checkVertices(static_cast<std::uint64_t>(options.radialSegments + 1) * static_cast<std::uint64_t>(options.tubularSegments + 1), "torus");

    // The grid runs `u` along the ring and `v` around the tube from its outer side up, so it faces out of the tube.
    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.tubularSegments, options.radialSegments).build([&options](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(options.tubularSegments);
        const float v = static_cast<float>(row) / static_cast<float>(options.radialSegments);
        const float around = arcAngle(0.0F, options.arc, column, options.tubularSegments);
        const float turn = arcAngle(0.0F, math::Math::kTau, row, options.radialSegments);
        const math::Vec3 radial{math::Math::sin(around), 0.0F, math::Math::cos(around)};
        const math::Vec3 normal = radial * math::Math::cos(turn) + math::Vec3::up() * math::Math::sin(turn);
        return Grid::Point{.position = radial * options.radius + normal * options.tube, .normal = normal, .uv = {u, 1.0F - v}};
    }, true);
    // clang-format on
    finish(mesh, options.tangents);
    return mesh;
}

// The knot winds `p` times around `y` while it winds `q` times around the circle of the radius, and the tube follows the frames of its curve.
MeshData3D Primitives3D::torusKnot(const TorusKnotOptions& options) {
    checkSize(options.radius, "radius");
    checkSize(options.tube, "tube radius");
    checkSegments(options.tubularSegments, 3, "segments along the tube");
    checkSegments(options.radialSegments, 3, "segments around the tube");
    checkSegments(options.p, 1, "turns around the axis");
    checkSegments(options.q, 1, "turns through the hole");
    checkVertices(static_cast<std::uint64_t>(options.radialSegments + 1) * static_cast<std::uint64_t>(options.tubularSegments + 1), "torus knot");

    // clang-format off
    const auto pointAt = [&options](float t) {
        const float angle = t * math::Math::kTau * static_cast<float>(options.p);
        const float twist = static_cast<float>(options.q) / static_cast<float>(options.p) * angle;
        const float distance = options.radius * (2.0F + math::Math::cos(twist)) * 0.5F;
        return math::Vec3{distance * math::Math::sin(angle), options.radius * math::Math::sin(twist) * 0.5F, distance * math::Math::cos(angle)};
    };
    // clang-format on

    MeshData3D mesh;
    const float step = 1e-3F;
    // clang-format off
    Grid(mesh, options.tubularSegments, options.radialSegments).build([&](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(options.tubularSegments);
        const float v = static_cast<float>(row) / static_cast<float>(options.radialSegments);
        // The knot closes, so its last ring takes the exact frame of its first.
        const float along = column == options.tubularSegments ? 0.0F : u;
        const math::Vec3 center = pointAt(along);
        const math::Vec3 tangent = (pointAt(along + step) - pointAt(along - step)).getNormalized();
        const math::Vec3 bend = pointAt(along + step) + pointAt(along - step) - center * 2.0F;
        const math::Vec3 normal = math::Vec3::projectOnPlane(bend.isZero() ? math::Vec3::up() : bend, tangent).getNormalized();
        const math::Vec3 binormal = math::Vec3::cross(tangent, normal);
        const float turn = arcAngle(0.0F, math::Math::kTau, row, options.radialSegments);
        const math::Vec3 outward = normal * math::Math::cos(turn) - binormal * math::Math::sin(turn);
        return Grid::Point{.position = center + outward * options.tube, .normal = outward, .uv = {u, 1.0F - v}};
    }, true);
    // clang-format on
    finish(mesh, options.tangents);
    return mesh;
}

// Moves the corners of a solid around the origin onto the unit sphere and turns its triangles to face out.
void Primitives3D::normalizeSolid(Solid& base) {
    for (math::Vec3& vertex : base.vertices) {
        vertex = vertex.getNormalized();
    }

    for (std::size_t corner = 0; corner + 2 < base.triangles.size(); corner += 3) {
        const math::Vec3 a = base.vertices[base.triangles[corner]];
        const math::Vec3 b = base.vertices[base.triangles[corner + 1]];
        const math::Vec3 c = base.vertices[base.triangles[corner + 2]];
        if (math::Vec3::dot(math::Vec3::cross(b - a, c - a), a + b + c) < 0.0F) {
            std::swap(base.triangles[corner + 1], base.triangles[corner + 2]);
        }
    }
}

Primitives3D::Solid Primitives3D::tetrahedronSolid() {
    Solid base{.vertices = {{1, 1, 1}, {-1, -1, 1}, {-1, 1, -1}, {1, -1, -1}}, .triangles = {2, 1, 0, 0, 3, 2, 1, 3, 0, 2, 3, 1}};
    normalizeSolid(base);
    return base;
}

Primitives3D::Solid Primitives3D::octahedronSolid() {
    Solid base{.vertices = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}, .triangles = {0, 2, 4, 0, 4, 3, 0, 3, 5, 0, 5, 2, 1, 2, 5, 1, 5, 3, 1, 3, 4, 1, 4, 2}};
    normalizeSolid(base);
    return base;
}

Primitives3D::Solid Primitives3D::icosahedronSolid() {
    const float t = (1.0F + std::sqrt(5.0F)) / 2.0F;
    Solid base{
        .vertices = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}},
        .triangles = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1},
    };
    normalizeSolid(base);
    return base;
}

// The dodecahedron is the dual of the icosahedron: a corner at the middle of each face of the icosahedron, and a face of five corners around each of its corners.
Primitives3D::Solid Primitives3D::dodecahedronSolid() {
    const Solid icosahedron = icosahedronSolid();
    Solid base;
    for (std::size_t corner = 0; corner + 2 < icosahedron.triangles.size(); corner += 3) {
        const math::Vec3 middle = icosahedron.vertices[icosahedron.triangles[corner]] + icosahedron.vertices[icosahedron.triangles[corner + 1]] + icosahedron.vertices[icosahedron.triangles[corner + 2]];
        base.vertices.push_back(middle.getNormalized());
    }

    for (std::uint32_t vertex = 0; vertex < icosahedron.vertices.size(); ++vertex) {
        const math::Vec3 axis = icosahedron.vertices[vertex].getNormalized();
        const math::Vec3 side = math::Vec3::cross(axis, std::abs(axis.y) < 0.9F ? math::Vec3::up() : math::Vec3::right()).getNormalized();
        const math::Vec3 other = math::Vec3::cross(axis, side);
        std::vector<std::pair<float, std::uint32_t>> around;
        for (std::size_t corner = 0; corner < icosahedron.triangles.size(); ++corner) {
            if (icosahedron.triangles[corner] == vertex) {
                const auto face = static_cast<std::uint32_t>(corner / 3);
                const math::Vec3 offset = base.vertices[face] - axis;
                around.emplace_back(math::Math::atan2(math::Vec3::dot(offset, other), math::Vec3::dot(offset, side)), face);
            }
        }

        std::ranges::sort(around);
        for (std::size_t corner = 1; corner + 1 < around.size(); ++corner) {
            base.triangles.insert(base.triangles.end(), {around[0].second, around[corner].second, around[corner + 1].second});
        }
    }

    normalizeSolid(base);
    return base;
}

math::Vec2 Primitives3D::sphericalUv(math::Vec3 direction) noexcept {
    const float u = math::Math::atan2(direction.x, direction.z) / math::Math::kTau + 0.5F;
    const float v = math::Math::acos(std::clamp(direction.y, -1.0F, 1.0F)) / math::Math::kPi;
    return {u, v};
}

// Splits each triangle into `(subdivisions + 1)` squared triangles, projected onto the sphere of the radius when it shades smooth, and gives each triangle corners of its own with texture coordinates of the sphere that never wrap across a triangle.
MeshData3D Primitives3D::solid(const Solid& base, float radius, int subdivisions, bool sphere, bool tangents) {
    checkSize(radius, "radius");
    const auto split = static_cast<std::size_t>(subdivisions) + 1;
    const std::uint64_t vertices = std::uint64_t{base.triangles.size()} * split * split;
    checkVertices(vertices, "polyhedron");
    const bool smooth = sphere || subdivisions > 0;

    MeshData3D mesh;
    mesh.positions.reserve(static_cast<std::size_t>(vertices));
    for (std::size_t corner = 0; corner + 2 < base.triangles.size(); corner += 3) {
        const std::array<std::uint32_t, 3> corners{base.triangles[corner], base.triangles[corner + 1], base.triangles[corner + 2]};
        // clang-format off
        const auto pointAt = [&](std::size_t i, std::size_t j) {
            const std::array<std::size_t, 3> weights{split - i - j, i, j};
            const math::Vec3 point = solidPoint(base, corners, weights, split);
            return smooth ? point.getNormalized() * radius : point * radius;
        };
        // clang-format on

        for (std::size_t j = 0; j < split; ++j) {
            for (std::size_t i = 0; i + j < split; ++i) {
                std::array<std::array<math::Vec3, 3>, 2> pieces{{{pointAt(i, j), pointAt(i + 1, j), pointAt(i, j + 1)}, {pointAt(i + 1, j), pointAt(i + 1, j + 1), pointAt(i, j + 1)}}};
                const std::size_t count = i + j + 1 < split ? 2 : 1;
                for (std::size_t piece = 0; piece < count; ++piece) {
                    const std::array<math::Vec3, 3>& points = pieces[piece];
                    const math::Vec3 face = math::Vec3::cross(points[1] - points[0], points[2] - points[0]).getNormalized();
                    std::array<math::Vec2, 3> uvs{sphericalUv(points[0].getNormalized()), sphericalUv(points[1].getNormalized()), sphericalUv(points[2].getNormalized())};
                    // A triangle that crosses the seam behind the solid takes its coordinates on one side of it.
                    const float widest = std::max({uvs[0].x, uvs[1].x, uvs[2].x});
                    for (math::Vec2& uv : uvs) {
                        uv.x += widest - uv.x > 0.5F ? 1.0F : 0.0F;
                    }

                    for (std::size_t vertex = 0; vertex < 3; ++vertex) {
                        mesh.indices.push_back(static_cast<std::uint32_t>(mesh.positions.size()));
                        mesh.positions.push_back(points[vertex]);
                        mesh.normals.push_back(smooth ? points[vertex].getNormalized() : face);
                        mesh.uv0.push_back(uvs[vertex]);
                    }
                }
            }
        }
    }

    finish(mesh, tangents);
    return mesh;
}

// A point of a subdivided face, the corners of the solid weighed by their shares of `split`. The corners add up in the order of their places in the solid, so the faces on both sides of an edge compute its points the same way and meet at the very same positions.
math::Vec3 Primitives3D::solidPoint(const Solid& base, std::span<const std::uint32_t, 3> corners, std::span<const std::size_t, 3> weights, std::size_t split) {
    std::array<std::size_t, 3> order{0, 1, 2};
    std::ranges::sort(order, [&corners](std::size_t left, std::size_t right) { return corners[left] < corners[right]; });

    math::Vec3 point{};
    for (const std::size_t place : order) {
        point += base.vertices[corners[place]] * (static_cast<float>(weights[place]) / static_cast<float>(split));
    }
    return point;
}

// The angle of a step of an arc of `steps` from `start`. An arc of a full turn or more ends at the very angle it starts at, so the last points of a closed surface take the exact places of its first and its seam closes without a crack.
float Primitives3D::arcAngle(float start, float arc, int step, int steps) noexcept {
    const bool closed = arc >= math::Math::kTau;
    const int place = closed && step == steps ? 0 : step;
    return start + static_cast<float>(place) / static_cast<float>(steps) * std::min(arc, math::Math::kTau);
}

MeshData3D Primitives3D::tetrahedron(const PolyhedronOptions& options) {
    checkSegments(options.subdivisions, 0, "subdivisions");
    return solid(tetrahedronSolid(), options.radius, options.subdivisions, false, options.tangents);
}

MeshData3D Primitives3D::octahedron(const PolyhedronOptions& options) {
    checkSegments(options.subdivisions, 0, "subdivisions");
    return solid(octahedronSolid(), options.radius, options.subdivisions, false, options.tangents);
}

MeshData3D Primitives3D::dodecahedron(const PolyhedronOptions& options) {
    checkSegments(options.subdivisions, 0, "subdivisions");
    return solid(dodecahedronSolid(), options.radius, options.subdivisions, false, options.tangents);
}

MeshData3D Primitives3D::icosahedron(const PolyhedronOptions& options) {
    checkSegments(options.subdivisions, 0, "subdivisions");
    return solid(icosahedronSolid(), options.radius, options.subdivisions, false, options.tangents);
}

MeshData3D Primitives3D::polyhedron(const CustomPolyhedronOptions& options) {
    checkSegments(options.subdivisions, 0, "subdivisions");
    if (options.vertices.size() < 4) {
        throw std::invalid_argument(std::format("A polyhedron needs 4 corners or more, but it has {}.", options.vertices.size()));
    }

    Solid base{.vertices = options.vertices, .triangles = {}};
    float farthest = 0.0F;
    for (const math::Vec3 vertex : options.vertices) {
        if (!vertex.isFinite()) {
            throw std::invalid_argument("A corner of a polyhedron is not finite.");
        }

        farthest = std::max(farthest, vertex.getLength());
    }

    for (std::size_t face = 0; face < options.faces.size(); ++face) {
        const std::vector<std::uint32_t>& corners = options.faces[face];
        if (corners.size() < 3) {
            throw std::invalid_argument(std::format("Face {} of a polyhedron needs 3 corners or more, but it has {}.", face + 1, corners.size()));
        }

        for (const std::uint32_t corner : corners) {
            if (corner >= options.vertices.size()) {
                throw std::invalid_argument(std::format("Face {} of a polyhedron names corner {}, past the last of its {} corners.", face + 1, corner + 1, options.vertices.size()));
            }
        }

        for (std::size_t corner = 1; corner + 1 < corners.size(); ++corner) {
            base.triangles.insert(base.triangles.end(), {corners[0], corners[corner], corners[corner + 1]});
        }
    }

    // A polyhedron without a radius keeps its size, and one with a radius scales so its farthest corner reaches it.
    if (!(farthest > 0.0F)) {
        throw std::invalid_argument("The corners of a polyhedron all lie at the origin.");
    }

    const float radius = options.radius > 0.0F ? options.radius : farthest;
    for (math::Vec3& vertex : base.vertices) {
        vertex = vertex / farthest;
    }

    return solid(base, radius, options.subdivisions, false, options.tangents);
}

// The patches of the teapot are bicubic Bezier patches of these corners, with `z` up, which the generator turns to `y` up.
const std::array<std::array<std::uint16_t, 16>, 32> Primitives3D::kTeapotPatches{{
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, {3, 16, 17, 18, 7, 19, 20, 21, 11, 22, 23, 24, 15, 25, 26, 27}, {18, 28, 29, 30, 21, 31, 32, 33, 24, 34, 35, 36, 27, 37, 38, 39}, {30, 40, 41, 0, 33, 42, 43, 4, 36, 44, 45, 8, 39, 46, 47, 12}, {12, 13, 14, 15, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59}, {15, 25, 26, 27, 51, 60, 61, 62, 55, 63, 64, 65, 59, 66, 67, 68}, {27, 37, 38, 39, 62, 69, 70, 71, 65, 72, 73, 74, 68, 75, 76, 77}, {39, 46, 47, 12, 71, 78, 79, 48, 74, 80, 81, 52, 77, 82, 83, 56}, {56, 57, 58, 59, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95}, {59, 66, 67, 68, 87, 96, 97, 98, 91, 99, 100, 101, 95, 102, 103, 104}, {68, 75, 76, 77, 98, 105, 106, 107, 101, 108, 109, 110, 104, 111, 112, 113}, {77, 82, 83, 56, 107, 114, 115, 84, 110, 116, 117, 88, 113, 118, 119, 92}, {120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135}, {123, 136, 137, 120, 127, 138, 139, 124, 131, 140, 141, 128, 135, 142, 143, 132}, {132, 133, 134, 135, 144, 145, 146, 147, 148, 149, 150, 151, 68, 152, 153, 154}, {135, 142, 143, 132, 147, 155, 156, 144, 151, 157, 158, 148, 154, 159, 160, 68}, {161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175, 176}, {164, 177, 178, 161, 168, 179, 180, 165, 172, 181, 182, 169, 176, 183, 184, 173}, {173, 174, 175, 176, 185, 186, 187, 188, 189, 190, 191, 192, 193, 194, 195, 196}, {176, 183, 184, 173, 188, 197, 198, 185, 192, 199, 200, 189, 196, 201, 202, 193}, {203, 203, 203, 203, 204, 205, 206, 207, 208, 208, 208, 208, 209, 210, 211, 212}, {203, 203, 203, 203, 207, 213, 214, 215, 208, 208, 208, 208, 212, 216, 217, 218}, {203, 203, 203, 203, 215, 219, 220, 221, 208, 208, 208, 208, 218, 222, 223, 224}, {203, 203, 203, 203, 221, 225, 226, 204, 208, 208, 208, 208, 224, 227, 228, 209}, {209, 210, 211, 212, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240}, {212, 216, 217, 218, 232, 241, 242, 243, 236, 244, 245, 246, 240, 247, 248, 249}, {218, 222, 223, 224, 243, 250, 251, 252, 246, 253, 254, 255, 249, 256, 257, 258}, {224, 227, 228, 209, 252, 259, 260, 229, 255, 261, 262, 233, 258, 263, 264, 237}, {265, 265, 265, 265, 266, 267, 268, 269, 270, 271, 272, 273, 92, 119, 118, 113}, {265, 265, 265, 265, 269, 274, 275, 276, 273, 277, 278, 279, 113, 112, 111, 104}, {265, 265, 265, 265, 276, 280, 281, 282, 279, 283, 284, 285, 104, 103, 102, 95}, {265, 265, 265, 265, 282, 286, 287, 266, 285, 288, 289, 270, 95, 94, 93, 92},
}};

const std::array<math::Vec3, 290> Primitives3D::kTeapotVertices{{
    {1.4F, 0.0F, 2.4F}, {1.4F, -0.784F, 2.4F}, {0.784F, -1.4F, 2.4F}, {0.0F, -1.4F, 2.4F}, {1.3375F, 0.0F, 2.53125F}, {1.3375F, -0.749F, 2.53125F}, {0.749F, -1.3375F, 2.53125F}, {0.0F, -1.3375F, 2.53125F}, {1.4375F, 0.0F, 2.53125F}, {1.4375F, -0.805F, 2.53125F}, {0.805F, -1.4375F, 2.53125F}, {0.0F, -1.4375F, 2.53125F}, {1.5F, 0.0F, 2.4F}, {1.5F, -0.84F, 2.4F}, {0.84F, -1.5F, 2.4F}, {0.0F, -1.5F, 2.4F}, {-0.784F, -1.4F, 2.4F}, {-1.4F, -0.784F, 2.4F}, {-1.4F, 0.0F, 2.4F}, {-0.749F, -1.3375F, 2.53125F}, {-1.3375F, -0.749F, 2.53125F}, {-1.3375F, 0.0F, 2.53125F}, {-0.805F, -1.4375F, 2.53125F}, {-1.4375F, -0.805F, 2.53125F}, {-1.4375F, 0.0F, 2.53125F}, {-0.84F, -1.5F, 2.4F}, {-1.5F, -0.84F, 2.4F}, {-1.5F, 0.0F, 2.4F}, {-1.4F, 0.784F, 2.4F}, {-0.784F, 1.4F, 2.4F}, {0.0F, 1.4F, 2.4F}, {-1.3375F, 0.749F, 2.53125F}, {-0.749F, 1.3375F, 2.53125F}, {0.0F, 1.3375F, 2.53125F}, {-1.4375F, 0.805F, 2.53125F}, {-0.805F, 1.4375F, 2.53125F}, {0.0F, 1.4375F, 2.53125F}, {-1.5F, 0.84F, 2.4F}, {-0.84F, 1.5F, 2.4F}, {0.0F, 1.5F, 2.4F}, {0.784F, 1.4F, 2.4F}, {1.4F, 0.784F, 2.4F}, {0.749F, 1.3375F, 2.53125F}, {1.3375F, 0.749F, 2.53125F}, {0.805F, 1.4375F, 2.53125F}, {1.4375F, 0.805F, 2.53125F}, {0.84F, 1.5F, 2.4F}, {1.5F, 0.84F, 2.4F}, {1.75F, 0.0F, 1.875F}, {1.75F, -0.98F, 1.875F}, {0.98F, -1.75F, 1.875F}, {0.0F, -1.75F, 1.875F}, {2.0F, 0.0F, 1.35F}, {2.0F, -1.12F, 1.35F}, {1.12F, -2.0F, 1.35F}, {0.0F, -2.0F, 1.35F}, {2.0F, 0.0F, 0.9F}, {2.0F, -1.12F, 0.9F}, {1.12F, -2.0F, 0.9F}, {0.0F, -2.0F, 0.9F}, {-0.98F, -1.75F, 1.875F}, {-1.75F, -0.98F, 1.875F}, {-1.75F, 0.0F, 1.875F}, {-1.12F, -2.0F, 1.35F}, {-2.0F, -1.12F, 1.35F}, {-2.0F, 0.0F, 1.35F}, {-1.12F, -2.0F, 0.9F}, {-2.0F, -1.12F, 0.9F}, {-2.0F, 0.0F, 0.9F}, {-1.75F, 0.98F, 1.875F}, {-0.98F, 1.75F, 1.875F}, {0.0F, 1.75F, 1.875F}, {-2.0F, 1.12F, 1.35F}, {-1.12F, 2.0F, 1.35F}, {0.0F, 2.0F, 1.35F}, {-2.0F, 1.12F, 0.9F}, {-1.12F, 2.0F, 0.9F}, {0.0F, 2.0F, 0.9F}, {0.98F, 1.75F, 1.875F}, {1.75F, 0.98F, 1.875F}, {1.12F, 2.0F, 1.35F}, {2.0F, 1.12F, 1.35F}, {1.12F, 2.0F, 0.9F}, {2.0F, 1.12F, 0.9F}, {2.0F, 0.0F, 0.45F}, {2.0F, -1.12F, 0.45F}, {1.12F, -2.0F, 0.45F}, {0.0F, -2.0F, 0.45F}, {1.5F, 0.0F, 0.225F}, {1.5F, -0.84F, 0.225F}, {0.84F, -1.5F, 0.225F}, {0.0F, -1.5F, 0.225F}, {1.5F, 0.0F, 0.15F}, {1.5F, -0.84F, 0.15F}, {0.84F, -1.5F, 0.15F}, {0.0F, -1.5F, 0.15F}, {-1.12F, -2.0F, 0.45F}, {-2.0F, -1.12F, 0.45F}, {-2.0F, 0.0F, 0.45F}, {-0.84F, -1.5F, 0.225F}, {-1.5F, -0.84F, 0.225F}, {-1.5F, 0.0F, 0.225F}, {-0.84F, -1.5F, 0.15F}, {-1.5F, -0.84F, 0.15F}, {-1.5F, 0.0F, 0.15F}, {-2.0F, 1.12F, 0.45F}, {-1.12F, 2.0F, 0.45F}, {0.0F, 2.0F, 0.45F}, {-1.5F, 0.84F, 0.225F}, {-0.84F, 1.5F, 0.225F}, {0.0F, 1.5F, 0.225F}, {-1.5F, 0.84F, 0.15F}, {-0.84F, 1.5F, 0.15F}, {0.0F, 1.5F, 0.15F}, {1.12F, 2.0F, 0.45F}, {2.0F, 1.12F, 0.45F}, {0.84F, 1.5F, 0.225F}, {1.5F, 0.84F, 0.225F}, {0.84F, 1.5F, 0.15F}, {1.5F, 0.84F, 0.15F}, {-1.6F, 0.0F, 2.025F}, {-1.6F, -0.3F, 2.025F}, {-1.5F, -0.3F, 2.25F}, {-1.5F, 0.0F, 2.25F}, {-2.3F, 0.0F, 2.025F}, {-2.3F, -0.3F, 2.025F}, {-2.5F, -0.3F, 2.25F}, {-2.5F, 0.0F, 2.25F}, {-2.7F, 0.0F, 2.025F}, {-2.7F, -0.3F, 2.025F}, {-3.0F, -0.3F, 2.25F}, {-3.0F, 0.0F, 2.25F}, {-2.7F, 0.0F, 1.8F}, {-2.7F, -0.3F, 1.8F}, {-3.0F, -0.3F, 1.8F}, {-3.0F, 0.0F, 1.8F}, {-1.5F, 0.3F, 2.25F}, {-1.6F, 0.3F, 2.025F}, {-2.5F, 0.3F, 2.25F}, {-2.3F, 0.3F, 2.025F}, {-3.0F, 0.3F, 2.25F}, {-2.7F, 0.3F, 2.025F}, {-3.0F, 0.3F, 1.8F}, {-2.7F, 0.3F, 1.8F}, {-2.7F, 0.0F, 1.575F}, {-2.7F, -0.3F, 1.575F}, {-3.0F, -0.3F, 1.35F}, {-3.0F, 0.0F, 1.35F}, {-2.5F, 0.0F, 1.125F}, {-2.5F, -0.3F, 1.125F}, {-2.65F, -0.3F, 0.9375F}, {-2.65F, 0.0F, 0.9375F}, {-2.0F, -0.3F, 0.9F}, {-1.9F, -0.3F, 0.6F}, {-1.9F, 0.0F, 0.6F}, {-3.0F, 0.3F, 1.35F}, {-2.7F, 0.3F, 1.575F}, {-2.65F, 0.3F, 0.9375F}, {-2.5F, 0.3F, 1.125F}, {-1.9F, 0.3F, 0.6F}, {-2.0F, 0.3F, 0.9F}, {1.7F, 0.0F, 1.425F}, {1.7F, -0.66F, 1.425F}, {1.7F, -0.66F, 0.6F}, {1.7F, 0.0F, 0.6F}, {2.6F, 0.0F, 1.425F}, {2.6F, -0.66F, 1.425F}, {3.1F, -0.66F, 0.825F}, {3.1F, 0.0F, 0.825F}, {2.3F, 0.0F, 2.1F}, {2.3F, -0.25F, 2.1F}, {2.4F, -0.25F, 2.025F}, {2.4F, 0.0F, 2.025F}, {2.7F, 0.0F, 2.4F}, {2.7F, -0.25F, 2.4F}, {3.3F, -0.25F, 2.4F}, {3.3F, 0.0F, 2.4F}, {1.7F, 0.66F, 0.6F}, {1.7F, 0.66F, 1.425F}, {3.1F, 0.66F, 0.825F}, {2.6F, 0.66F, 1.425F}, {2.4F, 0.25F, 2.025F}, {2.3F, 0.25F, 2.1F}, {3.3F, 0.25F, 2.4F}, {2.7F, 0.25F, 2.4F}, {2.8F, 0.0F, 2.475F}, {2.8F, -0.25F, 2.475F}, {3.525F, -0.25F, 2.49375F}, {3.525F, 0.0F, 2.49375F}, {2.9F, 0.0F, 2.475F}, {2.9F, -0.15F, 2.475F}, {3.45F, -0.15F, 2.5125F}, {3.45F, 0.0F, 2.5125F}, {2.8F, 0.0F, 2.4F}, {2.8F, -0.15F, 2.4F}, {3.2F, -0.15F, 2.4F}, {3.2F, 0.0F, 2.4F}, {3.525F, 0.25F, 2.49375F}, {2.8F, 0.25F, 2.475F}, {3.45F, 0.15F, 2.5125F}, {2.9F, 0.15F, 2.475F}, {3.2F, 0.15F, 2.4F}, {2.8F, 0.15F, 2.4F}, {0.0F, 0.0F, 3.15F}, {0.8F, 0.0F, 3.15F}, {0.8F, -0.45F, 3.15F}, {0.45F, -0.8F, 3.15F}, {0.0F, -0.8F, 3.15F}, {0.0F, 0.0F, 2.85F}, {0.2F, 0.0F, 2.7F}, {0.2F, -0.112F, 2.7F}, {0.112F, -0.2F, 2.7F}, {0.0F, -0.2F, 2.7F}, {-0.45F, -0.8F, 3.15F}, {-0.8F, -0.45F, 3.15F}, {-0.8F, 0.0F, 3.15F}, {-0.112F, -0.2F, 2.7F}, {-0.2F, -0.112F, 2.7F}, {-0.2F, 0.0F, 2.7F}, {-0.8F, 0.45F, 3.15F}, {-0.45F, 0.8F, 3.15F}, {0.0F, 0.8F, 3.15F}, {-0.2F, 0.112F, 2.7F}, {-0.112F, 0.2F, 2.7F}, {0.0F, 0.2F, 2.7F}, {0.45F, 0.8F, 3.15F}, {0.8F, 0.45F, 3.15F}, {0.112F, 0.2F, 2.7F}, {0.2F, 0.112F, 2.7F}, {0.4F, 0.0F, 2.55F}, {0.4F, -0.224F, 2.55F}, {0.224F, -0.4F, 2.55F}, {0.0F, -0.4F, 2.55F}, {1.3F, 0.0F, 2.55F}, {1.3F, -0.728F, 2.55F}, {0.728F, -1.3F, 2.55F}, {0.0F, -1.3F, 2.55F}, {1.3F, 0.0F, 2.4F}, {1.3F, -0.728F, 2.4F}, {0.728F, -1.3F, 2.4F}, {0.0F, -1.3F, 2.4F}, {-0.224F, -0.4F, 2.55F}, {-0.4F, -0.224F, 2.55F}, {-0.4F, 0.0F, 2.55F}, {-0.728F, -1.3F, 2.55F}, {-1.3F, -0.728F, 2.55F}, {-1.3F, 0.0F, 2.55F}, {-0.728F, -1.3F, 2.4F}, {-1.3F, -0.728F, 2.4F}, {-1.3F, 0.0F, 2.4F}, {-0.4F, 0.224F, 2.55F}, {-0.224F, 0.4F, 2.55F}, {0.0F, 0.4F, 2.55F}, {-1.3F, 0.728F, 2.55F}, {-0.728F, 1.3F, 2.55F}, {0.0F, 1.3F, 2.55F}, {-1.3F, 0.728F, 2.4F}, {-0.728F, 1.3F, 2.4F}, {0.0F, 1.3F, 2.4F}, {0.224F, 0.4F, 2.55F}, {0.4F, 0.224F, 2.55F}, {0.728F, 1.3F, 2.55F}, {1.3F, 0.728F, 2.55F}, {0.728F, 1.3F, 2.4F}, {1.3F, 0.728F, 2.4F}, {0.0F, 0.0F, 0.0F}, {1.425F, 0.0F, 0.0F}, {1.425F, 0.798F, 0.0F}, {0.798F, 1.425F, 0.0F}, {0.0F, 1.425F, 0.0F}, {1.5F, 0.0F, 0.075F}, {1.5F, 0.84F, 0.075F}, {0.84F, 1.5F, 0.075F}, {0.0F, 1.5F, 0.075F}, {-0.798F, 1.425F, 0.0F}, {-1.425F, 0.798F, 0.0F}, {-1.425F, 0.0F, 0.0F}, {-0.84F, 1.5F, 0.075F}, {-1.5F, 0.84F, 0.075F}, {-1.5F, 0.0F, 0.075F}, {-1.425F, -0.798F, 0.0F}, {-0.798F, -1.425F, 0.0F}, {0.0F, -1.425F, 0.0F}, {-1.5F, -0.84F, 0.075F}, {-0.84F, -1.5F, 0.075F}, {0.0F, -1.5F, 0.075F}, {0.798F, -1.425F, 0.0F}, {1.425F, -0.798F, 0.0F}, {0.84F, -1.5F, 0.075F}, {1.5F, -0.84F, 0.075F},
}};

MeshData3D Primitives3D::teapot(const TeapotOptions& options) {
    checkSize(options.size, "size");
    checkSegments(options.segments, 1, "segments on each side of a patch");
    checkVertices(kTeapotPatches.size() * static_cast<std::uint64_t>(options.segments + 1) * static_cast<std::uint64_t>(options.segments + 1), "teapot");
    constexpr float kHeight = 3.15F;
    constexpr float kLidScale = 1.077F;

    // The teapot takes its shape one unit tall and scales at the end, so the checks of cusps and of triangles without area mean the same at every size.
    MeshData3D mesh;
    for (std::size_t patch = 0; patch < kTeapotPatches.size(); ++patch) {
        // The lid grows a little on the plane, so it meets the rim of the body without a gap.
        const bool lid = patch >= 20 && patch < 28;
        std::array<math::Vec3, 16> controls{};
        for (std::size_t control = 0; control < 16; ++control) {
            const math::Vec3 source = kTeapotVertices[kTeapotPatches[patch][control]];
            const float spread = lid ? kLidScale : 1.0F;
            controls[control] = {source.x * spread / kHeight, source.z / kHeight - 0.5F, -source.y * spread / kHeight};
        }

        // clang-format off
        const auto bernstein = [](float t) {
            const float s = 1.0F - t;
            return std::array<float, 4>{s * s * s, 3.0F * t * s * s, 3.0F * t * t * s, t * t * t};
        };
        const auto slope = [](float t) {
            const float s = 1.0F - t;
            return std::array<float, 4>{-3.0F * s * s, 3.0F * s * s - 6.0F * t * s, 6.0F * t * s - 3.0F * t * t, 3.0F * t * t};
        };
        // clang-format on

        const auto first = static_cast<std::uint32_t>(mesh.positions.size());
        for (int row = 0; row <= options.segments; ++row) {
            for (int column = 0; column <= options.segments; ++column) {
                const float u = static_cast<float>(column) / static_cast<float>(options.segments);
                const float v = static_cast<float>(row) / static_cast<float>(options.segments);
                const std::array<float, 4> bu = bernstein(u);
                const std::array<float, 4> bv = bernstein(v);
                const std::array<float, 4> du = slope(u);
                const std::array<float, 4> dv = slope(v);
                math::Vec3 point{};
                math::Vec3 alongU{};
                math::Vec3 alongV{};
                for (std::size_t r = 0; r < 4; ++r) {
                    for (std::size_t c = 0; c < 4; ++c) {
                        const math::Vec3 control = controls[r * 4 + c];
                        point += control * (bv[r] * bu[c]);
                        alongU += control * (bv[r] * du[c]);
                        alongV += control * (dv[r] * bu[c]);
                    }
                }

                // The patches meet the axis at points where one direction vanishes, and there the normal runs along the axis.
                const math::Vec3 normal = math::Vec3::cross(alongU, alongV);
                const bool cusp = normal.getLengthSquared() < 1e-12F;
                mesh.positions.push_back(point);
                mesh.normals.push_back(cusp ? math::Vec3{0.0F, point.y > 0.0F ? 1.0F : -1.0F, 0.0F} : normal.getNormalized());
                mesh.uv0.push_back({u, 1.0F - v});
            }
        }

        for (int row = 0; row < options.segments; ++row) {
            for (int column = 0; column < options.segments; ++column) {
                const auto at = [&](int c, int r) { return first + static_cast<std::uint32_t>(r * (options.segments + 1) + c); };
                for (const std::array<std::uint32_t, 3> corners : {std::array{at(column, row), at(column + 1, row), at(column + 1, row + 1)}, std::array{at(column, row), at(column + 1, row + 1), at(column, row + 1)}}) {
                    const math::Vec3 a = mesh.positions[corners[0]];
                    const math::Vec3 b = mesh.positions[corners[1]];
                    const math::Vec3 c = mesh.positions[corners[2]];
                    const math::Vec3 face = math::Vec3::cross(b - a, c - a);
                    if (face.getLengthSquared() < 1e-14F) {
                        continue;
                    }

                    // The patches of the teapot do not all run their parameters the same way, so each triangle faces where its normals point.
                    const math::Vec3 normals = mesh.normals[corners[0]] + mesh.normals[corners[1]] + mesh.normals[corners[2]];
                    if (math::Vec3::dot(face, normals) < 0.0F) {
                        mesh.indices.insert(mesh.indices.end(), {corners[0], corners[2], corners[1]});
                    } else {
                        mesh.indices.insert(mesh.indices.end(), {corners[0], corners[1], corners[2]});
                    }
                }
            }
        }
    }

    for (math::Vec3& position : mesh.positions) {
        position = position * options.size;
    }

    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::surface(std::span<const math::Vec3> points, const SurfaceOptions& options) {
    checkSegments(options.columns, 1, "columns");
    checkSegments(options.rows, 1, "rows");
    const std::uint64_t expected = static_cast<std::uint64_t>(options.columns + 1) * static_cast<std::uint64_t>(options.rows + 1);
    checkVertices(expected, "surface");
    if (points.size() != expected) {
        throw std::invalid_argument(std::format("A surface of {} columns and {} rows takes {} points, but it has {}.", options.columns, options.rows, expected, points.size()));
    }

    for (const math::Vec3 point : points) {
        if (!point.isFinite()) {
            throw std::invalid_argument("A point of a surface is not finite.");
        }
    }

    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.columns, options.rows).build([&](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(options.columns);
        const float v = static_cast<float>(row) / static_cast<float>(options.rows);
        return Grid::Point{.position = points[static_cast<std::size_t>(row * (options.columns + 1) + column)], .normal = {}, .uv = {u, 1.0F - v}};
    }, false);
    // clang-format on
    mesh.generateNormals(options.smoothingAngle);
    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::parametric(const std::function<math::Vec3(float u, float v)>& function, const SurfaceOptions& options) {
    checkSegments(options.columns, 1, "columns");
    checkSegments(options.rows, 1, "rows");
    checkVertices(static_cast<std::uint64_t>(options.columns + 1) * static_cast<std::uint64_t>(options.rows + 1), "surface");
    std::vector<math::Vec3> points;
    points.reserve(static_cast<std::size_t>(options.columns + 1) * static_cast<std::size_t>(options.rows + 1));
    for (int row = 0; row <= options.rows; ++row) {
        for (int column = 0; column <= options.columns; ++column) {
            points.push_back(function(static_cast<float>(column) / static_cast<float>(options.columns), static_cast<float>(row) / static_cast<float>(options.rows)));
        }
    }

    return surface(points, options);
}

MeshData3D Primitives3D::shape(std::span<const std::vector<math::Vec2>> outlines, const ShapeOptions& options) {
    checkOutlines(outlines, "shape");
    const std::vector<std::vector<math::Vec2>> oriented = orientOutlines(outlines);
    MeshData3D mesh;
    appendCap(mesh, oriented, [](math::Vec2 point) { return math::Vec3{point.x, 0.0F, -point.y}; }, math::Vec3::up(), false);
    finish(mesh, options.tangents);
    return mesh;
}

// The layers of an extrusion run along `z`: the bevel of the back, the steps of the side and the bevel of the front, each the outlines moved in by its inset, joined by the side walls, and the caps close the first and last layers.
MeshData3D Primitives3D::extrude(std::span<const std::vector<math::Vec2>> outlines, const ExtrudeOptions& options) {
    checkOutlines(outlines, "extrusion");
    checkSize(options.depth, "depth");
    checkSegments(options.steps, 1, "steps");
    checkSegments(options.bevelSegments, 1, "segments of the bevel");
    if (!(std::isfinite(options.bevelThickness) && std::isfinite(options.bevelSize) && options.bevelThickness >= 0.0F && options.bevelSize >= 0.0F)) {
        throw std::invalid_argument("The bevel of an extrusion takes a thickness and a size that are finite numbers of 0 or more.");
    }

    const std::vector<std::vector<math::Vec2>> oriented = orientOutlines(outlines);
    const bool beveled = options.bevelThickness > 0.0F || options.bevelSize > 0.0F;

    // Each layer is its depth and its inset, from the back to the front.
    std::vector<std::pair<float, float>> layers;
    if (beveled) {
        for (int segment = 0; segment < options.bevelSegments; ++segment) {
            const float angle = static_cast<float>(segment) / static_cast<float>(options.bevelSegments) * math::Math::kHalfPi;
            layers.emplace_back(-options.bevelThickness * math::Math::cos(angle), options.bevelSize * (1.0F - math::Math::sin(angle)));
        }
    }

    for (int step = 0; step <= options.steps; ++step) {
        layers.emplace_back(static_cast<float>(step) / static_cast<float>(options.steps) * options.depth, 0.0F);
    }

    if (beveled) {
        for (int segment = options.bevelSegments - 1; segment >= 0; --segment) {
            const float angle = static_cast<float>(segment) / static_cast<float>(options.bevelSegments) * math::Math::kHalfPi;
            layers.emplace_back(options.depth + options.bevelThickness * math::Math::cos(angle), options.bevelSize * (1.0F - math::Math::sin(angle)));
        }
    }

    std::size_t pointCount = 0;
    for (const std::vector<math::Vec2>& outline : oriented) {
        pointCount += outline.size() + 1;
    }

    checkVertices(std::uint64_t{pointCount} * (layers.size() + 2), "extrusion");
    MeshData3D mesh;
    for (const std::vector<math::Vec2>& outline : oriented) {
        // The side walls of an outline share the points of each layer, so the normals smooth along the outline where it turns gently.
        std::vector<float> lengths{0.0F};
        for (std::size_t point = 0; point < outline.size(); ++point) {
            lengths.push_back(lengths.back() + math::Vec2::distance(outline[point], outline[(point + 1) % outline.size()]));
        }

        const auto first = static_cast<std::uint32_t>(mesh.positions.size());
        const auto stride = static_cast<std::uint32_t>(outline.size() + 1);
        for (const auto& [depth, inset] : layers) {
            const std::vector<math::Vec2> moved = inset > 0.0F ? insetOutline(outline, inset) : outline;
            for (std::size_t point = 0; point <= outline.size(); ++point) {
                const math::Vec2 place = moved[point % outline.size()];
                mesh.positions.push_back({place.x, place.y, depth});
                mesh.uv0.push_back({lengths[point], -depth});
            }
        }

        for (std::uint32_t layer = 0; layer + 1 < layers.size(); ++layer) {
            for (std::uint32_t point = 0; point < outline.size(); ++point) {
                const std::uint32_t a = first + layer * stride + point;
                const std::uint32_t b = a + 1;
                const std::uint32_t c = b + stride;
                const std::uint32_t d = a + stride;
                mesh.indices.insert(mesh.indices.end(), {a, b, c, a, c, d});
            }
        }
    }

    // The side walls take their normals by the smoothing angle, before the caps, whose normals stay flat.
    mesh.generateNormals(options.smoothingAngle);
    if (options.capped) {
        const float back = layers.front().first;
        const float front = layers.back().first;
        std::vector<std::vector<math::Vec2>> backOutlines;
        std::vector<std::vector<math::Vec2>> frontOutlines;
        for (const std::vector<math::Vec2>& outline : oriented) {
            backOutlines.push_back(layers.front().second > 0.0F ? insetOutline(outline, layers.front().second) : outline);
            frontOutlines.push_back(layers.back().second > 0.0F ? insetOutline(outline, layers.back().second) : outline);
        }

        appendCap(mesh, frontOutlines, [front](math::Vec2 point) { return math::Vec3{point.x, point.y, front}; }, {0.0F, 0.0F, 1.0F}, false);
        appendCap(mesh, backOutlines, [back](math::Vec2 point) { return math::Vec3{point.x, point.y, back}; }, {0.0F, 0.0F, 1.0F}, true);
    }

    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::text(const haylen::text::Layout& layout, const TextOptions& options) {
    checkSize(options.scale, "scale");
    const std::vector<std::vector<math::Vec2>> outlines = haylen::text::Outlines::make(layout, options.tolerance / options.scale);
    if (outlines.empty()) {
        throw std::invalid_argument("The text shows no outline to raise. Write letters of a TrueType or an OpenType font.");
    }

    return extrude(stand(outlines, layout.size * options.anchor, options.scale), options.extrude);
}

Primitives3D::RaisedImage Primitives3D::vectorImage(const graphics::VectorImage& image, const VectorImageOptions& options) {
    checkSize(options.scale, "scale");
    const std::vector<graphics::VectorImage::Area> areas = image.getAreas(options.tolerance / options.scale);
    if (areas.empty()) {
        throw std::invalid_argument("The vector image shows no shape to raise. Use an SVG document with fills or strokes.");
    }

    const math::Vec2 origin = image.getSize() * options.anchor;
    std::vector<MeshData3D> parts;
    std::vector<math::Color> colors;
    for (const graphics::VectorImage::Area& area : areas) {
        parts.push_back(extrude(stand(area.outlines, origin, options.scale), options.extrude));
        colors.push_back(area.color);
    }

    return {.mesh = MeshTools3D::merge(parts, {}), .colors = std::move(colors)};
}

// Turns outlines with y pointing down upright around the origin.
std::vector<std::vector<math::Vec2>> Primitives3D::stand(std::span<const std::vector<math::Vec2>> outlines, math::Vec2 origin, float scale) {
    std::vector<std::vector<math::Vec2>> standing(outlines.begin(), outlines.end());
    for (std::vector<math::Vec2>& outline : standing) {
        for (math::Vec2& point : outline) {
            point = {(point.x - origin.x) * scale, (origin.y - point.y) * scale};
        }
    }

    return standing;
}

MeshData3D Primitives3D::lathe(std::span<const math::Vec2> points, const LatheOptions& options) {
    checkSegments(options.segments, 3, "segments around");
    checkSize(options.phiLength, "arc");
    if (points.size() < 2) {
        throw std::invalid_argument(std::format("A lathe needs 2 points or more in its outline, but it has {}.", points.size()));
    }

    for (const math::Vec2 point : points) {
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || point.x < 0.0F) {
            throw std::invalid_argument("A point of the outline of a lathe must be finite, at a distance of 0 or more from the axis.");
        }
    }

    const auto rows = static_cast<int>(points.size()) - 1;
    checkVertices(static_cast<std::uint64_t>(options.segments + 1) * points.size() + 2 * static_cast<std::uint64_t>(options.segments + 2), "lathe");
    std::vector<float> lengths{0.0F};
    for (std::size_t point = 1; point < points.size(); ++point) {
        lengths.push_back(lengths.back() + math::Vec2::distance(points[point - 1], points[point]));
    }

    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.segments, rows).build([&](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(options.segments);
        const float angle = arcAngle(options.phiStart, options.phiLength, column, options.segments);
        const math::Vec2 point = points[static_cast<std::size_t>(row)];
        const float v = lengths.back() > 0.0F ? lengths[static_cast<std::size_t>(row)] / lengths.back() : 0.0F;
        return Grid::Point{.position = {point.x * math::Math::sin(angle), point.y, point.x * math::Math::cos(angle)}, .normal = {}, .uv = {u, 1.0F - v}};
    }, false);
    // clang-format on
    mesh.generateNormals(options.smoothingAngle);

    if (options.capped) {
        for (const bool top : {false, true}) {
            const math::Vec2 end = top ? points.back() : points.front();
            if (end.x <= 0.0F) {
                continue;
            }

            std::vector<math::Vec3> ring;
            for (int column = 0; column <= options.segments; ++column) {
                const float angle = arcAngle(options.phiStart, options.phiLength, column, options.segments);
                ring.push_back({end.x * math::Math::sin(angle), end.y, end.x * math::Math::cos(angle)});
            }

            // The end that the outline leaves upward faces down, and the one it reaches upward faces up.
            const math::Vec2 inward = top ? points[points.size() - 2] : points[1];
            const bool facesUp = inward.y < end.y;
            appendFan(mesh, ring, {0.0F, end.y, 0.0F}, math::Vec3::up(), !facesUp);
        }
    }

    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::tube(const math::Spline3D& curve, const TubeOptions& options) {
    checkSize(options.radius, "radius");
    checkSegments(options.tubularSegments, 1, "segments along the tube");
    checkSegments(options.radialSegments, 3, "segments around the tube");
    checkVertices(static_cast<std::uint64_t>(options.tubularSegments + 1) * static_cast<std::uint64_t>(options.radialSegments + 3), "tube");
    const std::vector<math::CurveFrame3D> frames = curve.getFrames(static_cast<std::size_t>(options.tubularSegments) + 1);

    // The tube turns away from the binormal as it goes around, so `u` along the curve crossed with `v` around it points out of the tube.
    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.tubularSegments, options.radialSegments).build([&](int column, int row) {
        const math::CurveFrame3D& frame = frames[static_cast<std::size_t>(column)];
        const float u = static_cast<float>(column) / static_cast<float>(options.tubularSegments);
        const float v = static_cast<float>(row) / static_cast<float>(options.radialSegments);
        const float turn = arcAngle(0.0F, math::Math::kTau, row, options.radialSegments);
        const math::Vec3 outward = frame.normal * math::Math::cos(turn) - frame.binormal * math::Math::sin(turn);
        return Grid::Point{.position = frame.position + outward * options.radius, .normal = outward, .uv = {u, 1.0F - v}};
    }, true);
    // clang-format on

    if (options.capped && !curve.isClosed()) {
        for (const bool end : {false, true}) {
            const math::CurveFrame3D& frame = end ? frames.back() : frames.front();
            std::vector<math::Vec3> ring;
            for (int row = options.radialSegments; row >= 0; --row) {
                const float turn = arcAngle(0.0F, math::Math::kTau, row, options.radialSegments);
                ring.push_back(frame.position + (frame.normal * math::Math::cos(turn) - frame.binormal * math::Math::sin(turn)) * options.radius);
            }

            appendFan(mesh, ring, frame.position, frame.tangent, !end);
        }
    }

    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::sweep(std::span<const math::Vec2> profile, const math::Spline3D& curve, const SweepOptions& options) {
    const std::array<std::vector<math::Vec2>, 1> single{std::vector<math::Vec2>(profile.begin(), profile.end())};
    checkOutlines(single, "sweep");
    checkSegments(options.segments, 1, "segments along the curve");
    const std::vector<math::Vec2> outline = orientOutlines(single).front();
    checkVertices((outline.size() + 1) * static_cast<std::uint64_t>(options.segments + 3), "sweep");
    const std::vector<math::CurveFrame3D> frames = curve.getFrames(static_cast<std::size_t>(options.segments) + 1);
    std::vector<float> lengths{0.0F};
    for (std::size_t point = 0; point < outline.size(); ++point) {
        lengths.push_back(lengths.back() + math::Vec2::distance(outline[point], outline[(point + 1) % outline.size()]));
    }

    // The grid runs `u` around the profile and `v` along the curve, so a profile that runs counter-clockwise on the plane of the normal and the binormal faces out.
    const auto place = [](const math::CurveFrame3D& frame, math::Vec2 point) { return frame.position + frame.normal * point.x + frame.binormal * point.y; };
    MeshData3D mesh;
    // clang-format off
    Grid(mesh, static_cast<int>(outline.size()), options.segments).build([&](int column, int row) {
        const math::CurveFrame3D& frame = frames[static_cast<std::size_t>(row)];
        const float along = static_cast<float>(row) / static_cast<float>(options.segments) * curve.getLength();
        return Grid::Point{.position = place(frame, outline[static_cast<std::size_t>(column) % outline.size()]), .normal = {}, .uv = {lengths[static_cast<std::size_t>(column)], -along}};
    }, false);
    // clang-format on
    mesh.generateNormals(options.smoothingAngle);

    if (options.capped && !curve.isClosed()) {
        const std::array<std::vector<math::Vec2>, 1> caps{outline};
        const math::CurveFrame3D& start = frames.front();
        const math::CurveFrame3D& end = frames.back();
        appendCap(mesh, caps, [&end, &place](math::Vec2 point) { return place(end, point); }, end.tangent, false);
        appendCap(mesh, caps, [&start, &place](math::Vec2 point) { return place(start, point); }, start.tangent, true);
    }

    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::loft(std::span<const std::vector<math::Vec3>> profiles, const LoftOptions& options) {
    if (profiles.size() < 2) {
        throw std::invalid_argument(std::format("A loft needs 2 profiles or more, but it has {}.", profiles.size()));
    }

    const std::size_t count = profiles.front().size();
    for (const std::vector<math::Vec3>& profile : profiles) {
        if (profile.size() < 3 || profile.size() != count) {
            throw std::invalid_argument(std::format("Every profile of a loft needs the same count of 3 points or more, but one has {} against {}.", profile.size(), count));
        }

        for (const math::Vec3 point : profile) {
            if (!point.isFinite()) {
                throw std::invalid_argument("A point of a profile of a loft is not finite.");
            }
        }
    }

    checkVertices((count + 1) * (profiles.size() + 2), "loft");
    MeshData3D mesh;
    // clang-format off
    Grid(mesh, static_cast<int>(count), static_cast<int>(profiles.size()) - 1).build([&](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(count);
        const float v = static_cast<float>(row) / static_cast<float>(profiles.size() - 1);
        return Grid::Point{.position = profiles[static_cast<std::size_t>(row)][static_cast<std::size_t>(column) % count], .normal = {}, .uv = {u, 1.0F - v}};
    }, false);
    // clang-format on
    mesh.generateNormals(options.smoothingAngle);

    if (options.capped) {
        for (const bool end : {false, true}) {
            const std::vector<math::Vec3>& profile = end ? profiles.back() : profiles.front();
            math::Vec3 center{};
            for (const math::Vec3 point : profile) {
                center += point;
            }

            center /= static_cast<float>(profile.size());
            math::Vec3 normal{};
            for (std::size_t point = 0; point < profile.size(); ++point) {
                normal += math::Vec3::cross(profile[point] - center, profile[(point + 1) % profile.size()] - center);
            }

            std::vector<math::Vec3> ring(profile.begin(), profile.end());
            ring.push_back(profile.front());
            appendFan(mesh, ring, center, normal.isZero() ? math::Vec3::up() : normal.getNormalized(), !end);
        }
    }

    finish(mesh, options.tangents);
    return mesh;
}

MeshData3D Primitives3D::nurbs(const math::NurbsSurface& surface, const NurbsOptions& options) {
    checkSegments(options.segmentsU, 1, "segments along u");
    checkSegments(options.segmentsV, 1, "segments along v");
    checkVertices(static_cast<std::uint64_t>(options.segmentsU + 1) * static_cast<std::uint64_t>(options.segmentsV + 1), "surface");
    MeshData3D mesh;
    // clang-format off
    Grid(mesh, options.segmentsU, options.segmentsV).build([&](int column, int row) {
        const float u = static_cast<float>(column) / static_cast<float>(options.segmentsU);
        const float v = static_cast<float>(row) / static_cast<float>(options.segmentsV);
        return Grid::Point{.position = surface.getPoint(u, v), .normal = {}, .uv = {u, 1.0F - v}};
    }, false);
    // clang-format on
    mesh.generateNormals(math::Math::kPi);
    finish(mesh, options.tangents);
    return mesh;
}

// Each axis has four edges at the corners of the other two.
std::vector<math::Vec3> Primitives3D::lineBox(const LineBoxOptions& options) {
    checkSize(options.size.x, "width");
    checkSize(options.size.y, "height");
    checkSize(options.size.z, "depth");
    checkSegments(options.widthSegments, 1, "segments along the width");
    checkSegments(options.heightSegments, 1, "segments along the height");
    checkSegments(options.depthSegments, 1, "segments along the depth");
    const std::array<int, 3> segments{options.widthSegments, options.heightSegments, options.depthSegments};
    const std::size_t total = static_cast<std::size_t>(segments[0]) + static_cast<std::size_t>(segments[1]) + static_cast<std::size_t>(segments[2]);
    checkVertices(total * 8, "line box");
    const std::array<math::Vec3, 3> axes{math::Vec3{options.size.x, 0.0F, 0.0F}, math::Vec3{0.0F, options.size.y, 0.0F}, math::Vec3{0.0F, 0.0F, options.size.z}};
    std::vector<math::Vec3> lines;
    lines.reserve(total * 8);
    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        const math::Vec3 second = axes[(axis + 1) % 3];
        const math::Vec3 third = axes[(axis + 2) % 3];
        const auto count = static_cast<float>(segments[axis]);
        for (const auto& [up, side] : {std::pair{-0.5F, -0.5F}, std::pair{0.5F, -0.5F}, std::pair{0.5F, 0.5F}, std::pair{-0.5F, 0.5F}}) {
            const math::Vec3 middle = second * up + third * side;
            for (int segment = 0; segment < segments[axis]; ++segment) {
                lines.push_back(middle + axes[axis] * (static_cast<float>(segment) / count - 0.5F));
                lines.push_back(middle + axes[axis] * (static_cast<float>(segment + 1) / count - 0.5F));
            }
        }
    }

    return lines;
}

std::vector<math::Vec3> Primitives3D::edges(const MeshData3D& mesh, float thresholdAngle) {
    mesh.validate();
    if (!math::AngleLimit::halfTurn().holds(thresholdAngle)) {
        throw std::invalid_argument("The threshold angle of the edges of a mesh must be an angle from 0 to pi radians.");
    }

    // Each edge, by the positions of its ends in order, keeps the normals of the faces that hold it.
    using Key = std::pair<std::array<float, 3>, std::array<float, 3>>;
    std::map<Key, std::vector<math::Vec3>> faces;
    const std::size_t triangles = mesh.getIndexCount() / 3;
    for (std::size_t triangle = 0; triangle < triangles; ++triangle) {
        const std::array<math::Vec3, 3> points{mesh.positions[mesh.getCorner(triangle * 3)], mesh.positions[mesh.getCorner(triangle * 3 + 1)], mesh.positions[mesh.getCorner(triangle * 3 + 2)]};
        const math::Vec3 face = math::Vec3::cross(points[1] - points[0], points[2] - points[0]);
        if (face.isZero()) {
            continue;
        }

        for (std::size_t corner = 0; corner < 3; ++corner) {
            std::array<float, 3> from{points[corner].x, points[corner].y, points[corner].z};
            std::array<float, 3> to{points[(corner + 1) % 3].x, points[(corner + 1) % 3].y, points[(corner + 1) % 3].z};
            faces[from < to ? Key{from, to} : Key{to, from}].push_back(face.getNormalized());
        }
    }

    const float threshold = math::Math::cos(thresholdAngle);
    std::vector<math::Vec3> lines;
    for (const auto& [key, normals] : faces) {
        bool sharp = normals.size() == 1;
        for (std::size_t first = 0; first < normals.size() && !sharp; ++first) {
            for (std::size_t second = first + 1; second < normals.size(); ++second) {
                sharp = sharp || math::Vec3::dot(normals[first], normals[second]) < threshold;
            }
        }

        if (sharp) {
            lines.push_back({key.first[0], key.first[1], key.first[2]});
            lines.push_back({key.second[0], key.second[1], key.second[2]});
        }
    }

    return lines;
}

std::vector<math::Vec3> Primitives3D::wireframe(const MeshData3D& mesh) {
    mesh.validate();
    std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;
    const std::size_t corners = mesh.getIndexCount();
    pairs.reserve(corners);
    for (std::size_t corner = 0; corner < corners; corner += 3) {
        for (std::size_t side = 0; side < 3; ++side) {
            const std::uint32_t from = mesh.getCorner(corner + side);
            const std::uint32_t to = mesh.getCorner(corner + (side + 1) % 3);
            pairs.emplace_back(std::min(from, to), std::max(from, to));
        }
    }

    std::ranges::sort(pairs);
    const auto [end, last] = std::ranges::unique(pairs);
    pairs.erase(end, last);
    std::vector<math::Vec3> lines;
    lines.reserve(pairs.size() * 2);
    for (const auto& [from, to] : pairs) {
        lines.push_back(mesh.positions[from]);
        lines.push_back(mesh.positions[to]);
    }

    return lines;
}

} // namespace haylen::graphics3d
