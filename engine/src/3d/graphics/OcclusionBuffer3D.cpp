#include "3d/graphics/OcclusionBuffer3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Plane3D.hpp"

namespace haylen::graphics3d {

void OcclusionBuffer3D::draw(const Sight& sight, std::span<const RenderWorld3D::Occluder> occluders, core::JobSystem& jobs) {
    shapes.clear();
    surfaces.clear();
    corners.clear();
    outlines.clear();
    choose(sight, occluders);
    if (candidates.empty()) {
        return;
    }

    const float aspect = std::isfinite(sight.aspect) && sight.aspect > 0.0F ? sight.aspect : 1.0F;
    columns = aspect >= 1.0F ? kCells : std::clamp(static_cast<int>(std::ceil(static_cast<float>(kCells) * aspect)), kMinCells, kCells);
    rows = aspect >= 1.0F ? std::clamp(static_cast<int>(std::ceil(static_cast<float>(kCells) / aspect)), kMinCells, kCells) : kCells;
    view = sight.viewMatrix;
    lens = sight.projection;
    perspective = lens.get(3, 3) == 0.0F;
    addHalfSpaces(sight);
    for (const Candidate& candidate : candidates) {
        addShape(sight, occluders[candidate.place]);
    }

    cells.assign(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows), -std::numeric_limits<float>::infinity());
    blocks.assign(static_cast<std::size_t>(kMaxBlocks) * kMaxBlocks, -std::numeric_limits<float>::infinity());
    const int bands = (rows + kBandRows - 1) / kBandRows;
    // clang-format off
    jobs.parallelFor(0, static_cast<std::size_t>(bands), 1, [this](std::size_t begin, std::size_t end) {
        for (std::size_t band = begin; band < end; ++band) {
            drawBand(static_cast<int>(band));
        }
    });
    // clang-format on
}

// The occluders that cover the most of the sight come first, by the square of their radius over their distance, or by their radius alone without perspective, until the triangles of the view run out.
void OcclusionBuffer3D::choose(const Sight& sight, std::span<const RenderWorld3D::Occluder> occluders) {
    candidates.clear();
    if (occluders.empty()) {
        return;
    }

    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(sight.projection * sight.viewMatrix, sight.depthRange);
    const bool distant = sight.projection.get(3, 3) == 0.0F;
    for (std::uint32_t place = 0; place < occluders.size(); ++place) {
        const RenderWorld3D::Occluder& occluder = occluders[place];
        if ((occluder.layers & sight.layers) == 0 || frustum.classify(occluder.bounds) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        const math::Vec3 center = sight.viewMatrix.apply(occluder.bounds.center);
        const float area = occluder.bounds.radius * occluder.bounds.radius;
        const float reach = distant ? std::max(math::Vec3::dot(center, center), std::numeric_limits<float>::min()) : 1.0F;
        candidates.push_back({.cover = area / reach, .place = place});
    }

    // clang-format off
    std::ranges::sort(candidates, [](const Candidate& lhs, const Candidate& rhs) {
        return lhs.cover != rhs.cover ? lhs.cover > rhs.cover : lhs.place < rhs.place;
    });
    std::size_t triangles = 0;
    std::size_t kept = 0;
    std::erase_if(candidates, [&](const Candidate& candidate) {
        const std::size_t count = occluders[candidate.place].mesh->getTriangleCount();
        if (kept == kMaxOccluders || triangles + count > kMaxTriangles) {
            return true;
        }

        triangles += count;
        ++kept;
        return false;
    });
    // clang-format on
}

// A surface draws between the near and the far plane of the projection, whatever its range and direction of depth, and in perspective only in front of the eye.
void OcclusionBuffer3D::addHalfSpaces(const Sight& sight) {
    halfSpaceCount = 0;
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(sight.projection, sight.depthRange);
    for (const math::Plane3D& plane : frustum.getPlanes().subspan(4)) {
        halfSpaces[halfSpaceCount] = {.x = plane.normal.x, .y = plane.normal.y, .z = plane.normal.z, .offset = -static_cast<double>(plane.distance)};
        ++halfSpaceCount;
    }

    if (perspective) {
        halfSpaces[halfSpaceCount] = {.z = -1.0, .offset = -kMinDepth};
        ++halfSpaceCount;
    }
}

// The triangles that face the camera draw, and those of an open mesh from both sides. The image of an occluder ends only where a triangle that draws meets one that does not, one that faces the other way or none, and where a plane cuts it.
void OcclusionBuffer3D::addShape(const Sight& sight, const RenderWorld3D::Occluder& occluder) {
    const OccluderMesh3D& mesh = *occluder.mesh;
    const math::Mat4 placed = sight.viewMatrix * occluder.transform;
    const bool mirrored = placed.getDeterminant() < 0.0F;
    vertices.clear();
    for (const math::Vec3 position : mesh.getPositions()) {
        const math::Vec3 point = placed.apply(position);
        vertices.push_back({.x = point.x, .y = point.y, .z = point.z});
    }

    Shape shape{.firstSurface = surfaces.size(), .firstOutline = outlines.size(), .firstRow = rows, .lastRow = -1, .firstColumn = columns, .lastColumn = -1};
    const std::span<const std::uint32_t> indices = mesh.getIndices();
    facings.clear();
    for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3) {
        const Corner& a = vertices[indices[corner]];
        const Corner& b = vertices[indices[corner + 1]];
        const Corner& c = vertices[indices[corner + 2]];
        facings.push_back(getFacing(a, b, c, mirrored));
        const bool draws = mesh.isClosed() ? facings.back() == Facing::Front : facings.back() != Facing::None;
        if (!draws) {
            continue;
        }

        Polygon polygon{.corners = {a, b, c}, .count = 3};
        for (std::size_t half = 0; half < halfSpaceCount && polygon.count != 0; ++half) {
            cut(polygon, halfSpaces[half]);
        }

        addSurface(polygon);
    }

    shape.surfaceCount = surfaces.size() - shape.firstSurface;
    if (shape.surfaceCount == 0) {
        outlines.resize(shape.firstOutline);
        return;
    }

    for (const OccluderMesh3D::Edge& edge : mesh.getEdges()) {
        if (edge.first == OccluderMesh3D::kNoTriangle || facings[edge.first] != facings[edge.second]) {
            addOutline(vertices[edge.start], vertices[edge.end]);
        }
    }

    shape.outlineCount = outlines.size() - shape.firstOutline;
    for (std::size_t index = shape.firstSurface; index < surfaces.size(); ++index) {
        const Surface& surface = surfaces[index];
        shape.firstRow = std::min(shape.firstRow, surface.firstRow);
        shape.lastRow = std::max(shape.lastRow, surface.lastRow);
        for (const Cell& corner : std::span(corners).subspan(surface.firstCorner, surface.cornerCount)) {
            shape.firstColumn = std::min(shape.firstColumn, toCell(corner.x - kSurfaceReach, columns));
            shape.lastColumn = std::max(shape.lastColumn, toCell(corner.x + kSurfaceReach, columns));
        }
    }

    shapes.push_back(shape);
}

// The nearness of a plane is linear over the image, one over the depth in perspective and the depth turned around without it, so three corners give it everywhere.
void OcclusionBuffer3D::addSurface(const Polygon& polygon) {
    if (polygon.count < 3) {
        return;
    }

    std::array<Cell, kMaxCorners> points{};
    double left = std::numeric_limits<double>::infinity();
    double right = -left;
    double top = left;
    double bottom = -left;
    Surface surface{.firstCorner = static_cast<std::uint32_t>(corners.size()), .cornerCount = static_cast<std::uint32_t>(polygon.count), .farthest = left, .nearest = -left};
    for (std::size_t index = 0; index < polygon.count; ++index) {
        const Cell point = project(polygon.corners[index]);
        points[index] = point;
        left = std::min(left, point.x);
        right = std::max(right, point.x);
        top = std::min(top, point.y);
        bottom = std::max(bottom, point.y);
        surface.farthest = std::min(surface.farthest, point.nearness);
        surface.nearest = std::max(surface.nearest, point.nearness);
    }

    // The side that a cut leaves ends the image of the occluder, also where the rest of the polygon lies outside of the image.
    for (std::size_t index = 0; index < polygon.count; ++index) {
        if (polygon.corners[index].cut) {
            outlines.push_back({.start = points[index], .end = points[(index + 1) % polygon.count]});
        }
    }

    if (right < 0.0 || left > columns || bottom < 0.0 || top > rows) {
        return;
    }

    surface.firstRow = toCell(top - kSurfaceReach, rows);
    surface.lastRow = toCell(bottom + kSurfaceReach, rows);
    surface.offset = surface.farthest;
    double largest = kMinArea;
    for (std::size_t index = 1; index + 1 < polygon.count; ++index) {
        const Cell& a = points[0];
        const Cell& b = points[index];
        const Cell& c = points[index + 1];
        const double area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
        if (std::abs(area) <= largest) {
            continue;
        }

        largest = std::abs(area);
        surface.slopeX = ((b.nearness - a.nearness) * (c.y - a.y) - (c.nearness - a.nearness) * (b.y - a.y)) / area;
        surface.slopeY = ((c.nearness - a.nearness) * (b.x - a.x) - (b.nearness - a.nearness) * (c.x - a.x)) / area;
        surface.offset = a.nearness - surface.slopeX * a.x - surface.slopeY * a.y;
    }

    corners.insert(corners.end(), points.begin(), points.begin() + static_cast<std::ptrdiff_t>(polygon.count));
    surfaces.push_back(surface);
}

void OcclusionBuffer3D::addOutline(const Corner& start, const Corner& end) {
    Corner first = start;
    Corner last = end;
    for (const HalfSpace& half : std::span(halfSpaces).first(halfSpaceCount)) {
        const double from = half.measure(first);
        const double to = half.measure(last);
        if (from < 0.0 && to < 0.0) {
            return;
        }

        if (from >= 0.0 && to >= 0.0) {
            continue;
        }

        const double share = from / (from - to);
        const Corner crossing{.x = std::lerp(first.x, last.x, share), .y = std::lerp(first.y, last.y, share), .z = std::lerp(first.z, last.z, share)};
        (from < 0.0 ? first : last) = crossing;
    }

    outlines.push_back({.start = project(first), .end = project(last)});
}

void OcclusionBuffer3D::cut(Polygon& polygon, const HalfSpace& half) noexcept {
    std::array<double, kMaxCorners> distances{};
    bool whole = true;
    for (std::size_t index = 0; index < polygon.count; ++index) {
        distances[index] = half.measure(polygon.corners[index]);
        whole = whole && distances[index] >= 0.0;
    }

    if (whole) {
        return;
    }

    Polygon kept;
    for (std::size_t index = 0; index < polygon.count; ++index) {
        const std::size_t next = (index + 1) % polygon.count;
        const Corner& corner = polygon.corners[index];
        const bool inside = distances[index] >= 0.0;
        if (inside) {
            kept.corners[kept.count] = corner;
            ++kept.count;
        }

        if (inside == (distances[next] >= 0.0)) {
            continue;
        }

        // The corner where the polygon leaves the half space starts the side that the cut leaves, and the one where it comes back starts the rest of its own side.
        const double share = distances[index] / (distances[index] - distances[next]);
        const Corner& other = polygon.corners[next];
        kept.corners[kept.count] = {.x = std::lerp(corner.x, other.x, share), .y = std::lerp(corner.y, other.y, share), .z = std::lerp(corner.z, other.z, share), .cut = inside || corner.cut};
        ++kept.count;
    }

    polygon = kept;
}

// Each shape draws into a band of its own first, where a cell that an outline touches stays open, and then joins the buffer with the cells that it covers whole.
void OcclusionBuffer3D::drawBand(int band) noexcept {
    constexpr float kUntouched = std::numeric_limits<float>::infinity();
    const int firstRow = band * kBandRows;
    const int lastRow = std::min(firstRow + kBandRows, rows) - 1;
    Band covered;
    covered.fill(kUntouched);
    for (const Shape& shape : shapes) {
        const int top = std::max(shape.firstRow, firstRow);
        const int bottom = std::min(shape.lastRow, lastRow);
        if (top > bottom) {
            continue;
        }

        for (const Surface& surface : std::span(surfaces).subspan(shape.firstSurface, shape.surfaceCount)) {
            for (int row = std::max(surface.firstRow, top); row <= std::min(surface.lastRow, bottom); ++row) {
                drawSurface(covered, surface, row);
            }
        }

        for (const Outline& outline : std::span(outlines).subspan(shape.firstOutline, shape.outlineCount)) {
            const int first = std::max(top, toCell(std::min(outline.start.y, outline.end.y) - kOutlineReach, rows));
            const int last = std::min(bottom, toCell(std::max(outline.start.y, outline.end.y) + kOutlineReach, rows));
            for (int row = first; row <= last; ++row) {
                drawOutline(covered, outline, shape, row);
            }
        }

        for (int row = top; row <= bottom; ++row) {
            float* const line = covered.data() + static_cast<std::ptrdiff_t>(row - firstRow) * kCells;
            float* const kept = cells.data() + static_cast<std::ptrdiff_t>(row) * columns;
            for (int column = shape.firstColumn; column <= shape.lastColumn; ++column) {
                kept[column] = line[column] == kUntouched ? kept[column] : std::max(kept[column], line[column]);
                line[column] = kUntouched;
            }
        }
    }

    measureBlocks(firstRow, lastRow);
}

// A cell takes the farthest nearness of the plane of the surface in the cell, which is at one of its corners, within the corners of the surface itself.
void OcclusionBuffer3D::drawSurface(Band& covered, const Surface& surface, int row) const noexcept {
    double left = std::numeric_limits<double>::infinity();
    double right = -left;
    const std::span<const Cell> points = std::span(corners).subspan(surface.firstCorner, surface.cornerCount);
    for (std::size_t index = 0; index < points.size(); ++index) {
        widen(points[index], points[(index + 1) % points.size()], row - kSurfaceReach, row + 1 + kSurfaceReach, left, right);
    }

    const Columns span = toColumns(left, right, kSurfaceReach);
    const double base = surface.offset + surface.slopeY * (row + (surface.slopeY < 0.0 ? 1 : 0)) + (surface.slopeX < 0.0 ? surface.slopeX : 0.0);
    float* const line = covered.data() + static_cast<std::ptrdiff_t>(row % kBandRows) * kCells;
    for (int column = span.first; column <= span.last; ++column) {
        const double nearness = std::clamp(base + surface.slopeX * column, surface.farthest, surface.nearest);
        line[column] = std::min(line[column], static_cast<float>(nearness));
    }
}

void OcclusionBuffer3D::drawOutline(Band& covered, const Outline& outline, const Shape& shape, int row) const noexcept {
    double left = std::numeric_limits<double>::infinity();
    double right = -left;
    widen(outline.start, outline.end, row - kOutlineReach, row + 1 + kOutlineReach, left, right);
    const Columns span = toColumns(left, right, kOutlineReach);
    float* const line = covered.data() + static_cast<std::ptrdiff_t>(row % kBandRows) * kCells;
    for (int column = std::max(span.first, shape.firstColumn); column <= std::min(span.last, shape.lastColumn); ++column) {
        line[column] = -std::numeric_limits<float>::infinity();
    }
}

void OcclusionBuffer3D::measureBlocks(int firstRow, int lastRow) noexcept {
    for (int row = firstRow; row <= lastRow; ++row) {
        float* const line = blocks.data() + static_cast<std::ptrdiff_t>(row / kBlockCells) * kMaxBlocks;
        const float* const kept = cells.data() + static_cast<std::ptrdiff_t>(row) * columns;
        if (row % kBlockCells == 0) {
            std::fill_n(line, kMaxBlocks, std::numeric_limits<float>::infinity());
        }

        for (int column = 0; column < columns; ++column) {
            line[column / kBlockCells] = std::min(line[column / kBlockCells], kept[column]);
        }
    }
}

void OcclusionBuffer3D::widen(const Cell& start, const Cell& end, double top, double bottom, double& left, double& right) noexcept {
    const Cell& upper = start.y <= end.y ? start : end;
    const Cell& lower = start.y <= end.y ? end : start;
    if (lower.y < top || upper.y > bottom) {
        return;
    }

    const double height = lower.y - upper.y;
    const double first = upper.y < top ? std::lerp(upper.x, lower.x, (top - upper.y) / height) : upper.x;
    const double last = lower.y > bottom ? std::lerp(upper.x, lower.x, (bottom - upper.y) / height) : lower.x;
    left = std::min({left, first, last});
    right = std::max({right, first, last});
}

OcclusionBuffer3D::Cell OcclusionBuffer3D::project(const Corner& corner) const noexcept {
    // clang-format off
    const auto measure = [this, &corner](std::size_t row) {
        return static_cast<double>(lens.get(row, 0)) * corner.x + static_cast<double>(lens.get(row, 1)) * corner.y + static_cast<double>(lens.get(row, 2)) * corner.z + static_cast<double>(lens.get(row, 3));
    };
    // clang-format on
    const double depth = measure(3);
    const double x = measure(0) / depth;
    const double y = measure(1) / depth;
    return {.x = (x * 0.5 + 0.5) * columns, .y = (y * 0.5 + 0.5) * rows, .nearness = perspective ? 1.0 / depth : corner.z};
}

// A triangle faces the camera when the eye lies in front of its plane, or without perspective when its normal points back along the view.
OcclusionBuffer3D::Facing OcclusionBuffer3D::getFacing(const Corner& a, const Corner& b, const Corner& c, bool mirrored) const noexcept {
    const Corner first{.x = b.x - a.x, .y = b.y - a.y, .z = b.z - a.z};
    const Corner second{.x = c.x - a.x, .y = c.y - a.y, .z = c.z - a.z};
    const Corner normal{.x = first.y * second.z - first.z * second.y, .y = first.z * second.x - first.x * second.z, .z = first.x * second.y - first.y * second.x};
    const double side = perspective ? -(normal.x * a.x + normal.y * a.y + normal.z * a.z) : normal.z;
    if (side == 0.0) {
        return Facing::None;
    }

    return (side > 0.0) != mirrored ? Facing::Front : Facing::Back;
}

OcclusionBuffer3D::Columns OcclusionBuffer3D::toColumns(double left, double right, double reach) const noexcept {
    if (left > right || right + reach < 0.0 || left - reach > columns) {
        return {};
    }

    return {.first = toCell(left - reach, columns), .last = toCell(right + reach, columns)};
}

int OcclusionBuffer3D::toCell(double value, int count) noexcept {
    return static_cast<int>(std::floor(std::clamp(value, 0.0, static_cast<double>(count - 1))));
}

// The cube around the sphere along the axes of the camera reaches the farthest in the image at its corners, and every cell it touches must hold a surface nearer than the nearest point of the sphere.
bool OcclusionBuffer3D::hides(const math::Sphere3D& sphere) const noexcept {
    if (shapes.empty()) {
        return false;
    }

    const math::Vec3 center = view.apply(sphere.center);
    const double radius = sphere.radius;
    const Corner front{.x = center.x, .y = center.y, .z = center.z + radius};
    const Corner back{.x = center.x, .y = center.y, .z = center.z - radius};
    if (perspective && -front.z <= kMinDepth) {
        return false;
    }

    double left = std::numeric_limits<double>::infinity();
    double right = -left;
    double top = left;
    double bottom = -left;
    for (const Corner& middle : {front, back}) {
        for (const double sideX : {-radius, radius}) {
            for (const double sideY : {-radius, radius}) {
                const Cell point = project({.x = middle.x + sideX, .y = middle.y + sideY, .z = middle.z});
                left = std::min(left, point.x);
                right = std::max(right, point.x);
                top = std::min(top, point.y);
                bottom = std::max(bottom, point.y);
            }
        }
    }

    if (right < 0.0 || left > columns || bottom < 0.0 || top > rows) {
        return true;
    }

    const auto nearest = static_cast<float>(project(front).nearness);
    const float needed = nearest + std::abs(nearest) * kNearnessMargin;
    const int firstColumn = toCell(left, columns);
    const int lastColumn = toCell(right, columns);
    const int firstRow = toCell(top, rows);
    const int lastRow = toCell(bottom, rows);
    for (int blockRow = firstRow / kBlockCells; blockRow <= lastRow / kBlockCells; ++blockRow) {
        for (int blockColumn = firstColumn / kBlockCells; blockColumn <= lastColumn / kBlockCells; ++blockColumn) {
            if (blocks[static_cast<std::size_t>(blockRow) * kMaxBlocks + static_cast<std::size_t>(blockColumn)] > needed) {
                continue;
            }

            for (int row = std::max(firstRow, blockRow * kBlockCells); row <= std::min(lastRow, blockRow * kBlockCells + kBlockCells - 1); ++row) {
                const float* const line = cells.data() + static_cast<std::ptrdiff_t>(row) * columns;
                for (int column = std::max(firstColumn, blockColumn * kBlockCells); column <= std::min(lastColumn, blockColumn * kBlockCells + kBlockCells - 1); ++column) {
                    if (!(line[column] > needed)) {
                        return false;
                    }
                }
            }
        }
    }

    return true;
}

} // namespace haylen::graphics3d
