#include "haylen/3d/graphics/MeshData3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <stdexcept>
#include <tuple>
#include <unordered_map>

#include "3d/graphics/CornerKey3D.hpp"
#include "3d/graphics/TangentSpace3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

std::size_t MeshData3D::getValueSize(Semantic semantic) noexcept {
    switch (semantic) {
    case Semantic::Position:
    case Semantic::Normal:
        return 3 * sizeof(float);
    case Semantic::Uv0:
    case Semantic::Uv1:
        return 2 * sizeof(float);
    case Semantic::Joints:
        return 4 * sizeof(std::uint16_t);
    case Semantic::Tangent:
    case Semantic::Color:
    case Semantic::Weights:
        break;
    }

    return 4 * sizeof(float);
}

bool MeshData3D::has(Semantic semantic) const noexcept {
    return getCount(semantic) != 0;
}

std::vector<MeshData3D::Submesh> MeshData3D::getSubmeshes() const {
    if (!submeshes.empty()) {
        return submeshes;
    }

    return {{.firstIndex = 0, .indexCount = static_cast<std::uint32_t>(getIndexCount()), .material = 0}};
}

void MeshData3D::readVertices(std::span<const std::byte> bytes, std::size_t stride, std::span<const VertexStream> streams) {
    if (stride == 0 || bytes.size() % stride != 0) {
        throw std::invalid_argument(std::format("The bytes of the vertices of a mesh hold {} bytes, which is no whole number of vertices of {} bytes.", bytes.size(), stride));
    }

    for (const VertexStream& stream : streams) {
        if (stream.offset + getValueSize(stream.semantic) > stride) {
            throw std::invalid_argument(std::format("The attribute \"{}\" of a mesh lies past the end of each vertex of {} bytes.", core::EnumNames<Semantic>::name(stream.semantic), stride));
        }
    }

    const std::size_t count = bytes.size() / stride;
    for (const VertexStream& stream : streams) {
        resizeAttribute(stream.semantic, count);
        for (std::size_t vertex = 0; vertex < count; ++vertex) {
            readValue(stream.semantic, vertex, bytes.data() + vertex * stride + stream.offset);
        }
    }
}

void MeshData3D::readIndices(std::span<const std::byte> bytes, gpu::Device::IndexType type) {
    if (type == gpu::Device::IndexType::None) {
        throw std::invalid_argument("The indices of a mesh come as integers of 16 or 32 bits.");
    }

    const std::size_t size = type == gpu::Device::IndexType::Uint16 ? sizeof(std::uint16_t) : sizeof(std::uint32_t);
    if (bytes.size() % size != 0) {
        throw std::invalid_argument(std::format("The bytes of the indices of a mesh hold {} bytes, which is no whole number of indices of {} bytes.", bytes.size(), size));
    }

    indices.resize(bytes.size() / size);
    for (std::size_t index = 0; index < indices.size(); ++index) {
        if (size == sizeof(std::uint16_t)) {
            std::uint16_t value = 0;
            std::memcpy(&value, bytes.data() + index * size, size);
            indices[index] = value;
        } else {
            std::memcpy(&indices[index], bytes.data() + index * size, size);
        }
    }
}

void MeshData3D::validate() const {
    validateVertices();

    const std::size_t vertices = positions.size();
    const std::size_t indexCount = getIndexCount();
    if (indexCount % 3 != 0) {
        throw std::invalid_argument(std::format("A mesh draws triangles, so it takes its {} three by three, but it has {}.", indices.empty() ? "vertices" : "indices", indexCount));
    }

    for (std::size_t place = 0; place < indices.size(); ++place) {
        if (indices[place] >= vertices) {
            throw std::invalid_argument(std::format("The index at place {} of a mesh names a vertex past the last of its {} vertices.", place + 1, vertices));
        }
    }

    for (const MorphTarget& target : morphTargets) {
        for (const auto& [kind, offsets] : {std::pair{"positions", &target.positions}, std::pair{"normals", &target.normals}, std::pair{"tangents", &target.tangents}}) {
            if (!offsets->empty() && offsets->size() != vertices) {
                throw std::invalid_argument(std::format("The morph target \"{}\" of a mesh moves {} {} of a mesh of {} vertices. Give it one offset for each vertex, or none.", target.name, offsets->size(), kind, vertices));
            }
        }
    }

    checkSubmeshes(submeshes, "");
    float above = 1.0F;
    for (std::size_t level = 0; level < lods.size(); ++level) {
        const Lod& lod = lods[level];
        if (!(lod.screenSize > 0.0F && lod.screenSize < above)) {
            throw std::invalid_argument("The levels of detail of a mesh must have screen sizes above 0 and below 1, each below the one before it.");
        }

        above = lod.screenSize;
        if (lod.submeshes.empty() && level + 1 < lods.size()) {
            throw std::invalid_argument(std::format("The level of detail {} of a mesh needs at least one submesh, since only the last level may draw nothing.", level + 1));
        }

        checkSubmeshes(lod.submeshes, std::format(" of the level of detail {}", level + 1));
    }
}

void MeshData3D::validateVertices() const {
    const std::size_t vertices = positions.size();
    if (vertices == 0) {
        throw std::invalid_argument("A mesh needs the positions of its vertices.");
    }

    for (const auto& [name, semantic] : core::EnumNames<Semantic>::kNames) {
        const std::size_t count = getCount(semantic);
        if (count != 0 && count != vertices) {
            throw std::invalid_argument(std::format("The attribute \"{}\" of a mesh and its positions differ in count, {} against {}. Give it one value for each vertex, or none.", name, count, vertices));
        }
    }

    if (joints.empty() != weights.empty()) {
        throw std::invalid_argument("A mesh with joints needs weights for its vertices, and one with weights needs joints.");
    }

    checkFinite();
}

std::size_t MeshData3D::removeDegenerateTriangles() {
    validate();

    const std::size_t triangles = getIndexCount() / 3;
    std::vector<std::uint32_t> kept;
    kept.reserve(triangles * 3);

    // The count of the triangles kept before each triangle, which moves the ranges of the submeshes.
    std::vector<std::uint32_t> keptBefore(triangles + 1, 0);
    for (std::size_t triangle = 0; triangle < triangles; ++triangle) {
        const std::uint32_t a = getCorner(triangle * 3);
        const std::uint32_t b = getCorner(triangle * 3 + 1);
        const std::uint32_t c = getCorner(triangle * 3 + 2);
        const math::Vec3 face = math::Vec3::cross(positions[b] - positions[a], positions[c] - positions[a]);
        const bool degenerate = a == b || b == c || a == c || face.isZero();
        if (!degenerate) {
            kept.insert(kept.end(), {a, b, c});
        }

        keptBefore[triangle + 1] = keptBefore[triangle] + (degenerate ? 0U : 1U);
    }

    const std::size_t removed = triangles - kept.size() / 3;
    if (removed == 0) {
        return 0;
    }

    // clang-format off
    const auto move = [&keptBefore](std::vector<Submesh>& ranges) {
        for (Submesh& range : ranges) {
            const std::uint32_t first = keptBefore[range.firstIndex / 3];
            const std::uint32_t end = keptBefore[(range.firstIndex + range.indexCount) / 3];
            range.firstIndex = first * 3;
            range.indexCount = (end - first) * 3;
        }
    };
    // clang-format on
    move(submeshes);
    for (Lod& lod : lods) {
        move(lod.submeshes);
    }

    indices = std::move(kept);
    return removed;
}

void MeshData3D::displace(const graphics::Image& heights, const Displacement& options) {
    validate();
    if (options.texCoord != 0 && options.texCoord != 1) {
        throw std::invalid_argument("A displacement reads the texture coordinates 0 or 1.");
    }

    const std::vector<math::Vec2>& coordinates = options.texCoord == 1 ? uv1 : uv0;
    if (normals.empty() || coordinates.empty()) {
        throw std::invalid_argument(std::format("A displacement moves the vertices along their normals by the texture coordinates {}, which the mesh lacks. Give the mesh normals and those texture coordinates.", options.texCoord));
    }

    if (heights.isEmpty()) {
        throw std::invalid_argument("A displacement reads a height image with pixels.");
    }

    if (!(std::isfinite(options.scale) && std::isfinite(options.midlevel))) {
        throw std::invalid_argument("The scale and the midlevel of a displacement must be finite numbers.");
    }

    // The vertices at one position move as one, so the mesh stays closed where its vertices split.
    std::unordered_map<CornerKey3D, DisplacedPosition, CornerKey3D::Hash> groups;
    groups.reserve(positions.size());
    for (std::size_t vertex = 0; vertex < positions.size(); ++vertex) {
        DisplacedPosition& group = groups[CornerKey3D::ofPosition(positions[vertex])];
        group.normal += normals[vertex];
        group.height += readHeight(heights, coordinates[vertex]);
        ++group.count;
    }

    for (math::Vec3& position : positions) {
        const DisplacedPosition& group = groups.at(CornerKey3D::ofPosition(position));
        const float length = group.normal.getLength();
        if (length > 0.0F) {
            const float height = group.height / static_cast<float>(group.count);
            position += group.normal / length * ((height - options.midlevel) * options.scale);
        }
    }

    normals.clear();
    tangents.clear();
    recomputeBounds();
}

// The red of the image between the four pixels nearest to the coordinates, which repeat past the edges, with the first row at the top as glTF lays an image out.
float MeshData3D::readHeight(const graphics::Image& heights, math::Vec2 coordinates) noexcept {
    const int width = heights.getWidth();
    const int height = heights.getHeight();
    const float column = coordinates.x * static_cast<float>(width) - 0.5F;
    const float row = coordinates.y * static_cast<float>(height) - 0.5F;
    const float left = std::floor(column);
    const float top = std::floor(row);
    const float across = column - left;
    const float down = row - top;
    const int x0 = wrapPixel(left, width);
    const int x1 = wrapPixel(left + 1.0F, width);
    const int y0 = wrapPixel(top, height);
    const int y1 = wrapPixel(top + 1.0F, height);
    const float upper = std::lerp(heights.getPixel(x0, y0).r, heights.getPixel(x1, y0).r, across);
    const float lower = std::lerp(heights.getPixel(x0, y1).r, heights.getPixel(x1, y1).r, across);
    return std::lerp(upper, lower, down);
}

int MeshData3D::wrapPixel(float value, int size) noexcept {
    const auto extent = static_cast<float>(size);
    const float wrapped = std::fmod(value, extent);
    const auto whole = static_cast<int>(wrapped < 0.0F ? wrapped + extent : wrapped);
    return std::min(whole, size - 1);
}

// Corners at one position take the faces around it, so the seams of the texture coordinates stay smooth, and a corner of a degenerate triangle, which has no face of its own, takes every face around it.
void MeshData3D::generateNormals(float smoothingAngle) {
    validate();
    if (!(smoothingAngle >= 0.0F && smoothingAngle <= math::Math::kPi)) {
        throw std::invalid_argument("The smoothing angle of the normals of a mesh must be an angle from 0 to pi radians.");
    }

    // Each face weighs on a corner by the angle of its triangle there, so the normal never depends on how the faces split into triangles.
    const std::size_t corners = getIndexCount();
    std::vector<math::Vec3> units(corners / 3);
    std::vector<float> angles(corners);
    for (std::size_t triangle = 0; triangle < units.size(); ++triangle) {
        const std::array<math::Vec3, 3> points{positions[getCorner(triangle * 3)], positions[getCorner(triangle * 3 + 1)], positions[getCorner(triangle * 3 + 2)]};
        const math::Vec3 face = math::Vec3::cross(points[1] - points[0], points[2] - points[0]);
        units[triangle] = face.isZero() ? math::Vec3{} : face / face.getLength();
        for (std::size_t vertex = 0; vertex < 3; ++vertex) {
            const math::Vec3 toNext = points[(vertex + 1) % 3] - points[vertex];
            const math::Vec3 toPrevious = points[(vertex + 2) % 3] - points[vertex];
            const float lengths = toNext.getLength() * toPrevious.getLength();
            angles[triangle * 3 + vertex] = lengths > 0.0F ? std::acos(std::clamp(math::Vec3::dot(toNext, toPrevious) / lengths, -1.0F, 1.0F)) : 0.0F;
        }
    }

    // The corners in the order of the bits of their positions, so the corners of one position follow each other.
    std::vector<CornerKey3D> keys(corners);
    std::vector<std::uint32_t> order(corners);
    for (std::uint32_t corner = 0; corner < corners; ++corner) {
        keys[corner] = CornerKey3D::ofPosition(positions[getCorner(corner)]);
        order[corner] = corner;
    }

    std::ranges::sort(order, [&keys](std::uint32_t lhs, std::uint32_t rhs) { return std::pair{keys[lhs], lhs} < std::pair{keys[rhs], rhs}; });

    const float threshold = std::cos(smoothingAngle) - 1e-5F;
    std::vector<CornerValue> values(corners);
    std::size_t groupBegin = 0;
    while (groupBegin < corners) {
        std::size_t groupEnd = groupBegin + 1;
        while (groupEnd < corners && keys[order[groupEnd]] == keys[order[groupBegin]]) {
            ++groupEnd;
        }

        for (std::size_t member = groupBegin; member < groupEnd; ++member) {
            const std::uint32_t corner = order[member];
            const math::Vec3 own = units[corner / 3];
            math::Vec3 sum{};
            for (std::size_t other = groupBegin; other < groupEnd; ++other) {
                const std::size_t face = order[other] / 3;
                if (!units[face].isZero() && (own.isZero() || math::Vec3::dot(own, units[face]) >= threshold)) {
                    sum = sum + units[face] * angles[order[other]];
                }
            }

            const math::Vec3 normal = sum.isZero() ? math::Vec3::up() : sum / sum.getLength();
            values[corner] = {getCorner(corner), math::Vec4::fromVec3(normal, 0.0F)};
        }

        groupBegin = groupEnd;
    }

    splitCorners(values, false);
}

void MeshData3D::generateTangents() {
    validate();
    if (normals.empty() || uv0.empty()) {
        throw std::invalid_argument("The tangents of a mesh come from its normals and its first texture coordinates, so the mesh needs both.");
    }

    const std::vector<math::Vec4> tangentsOfCorners = TangentSpace3D::compute(*this);
    std::vector<CornerValue> values(tangentsOfCorners.size());
    for (std::size_t corner = 0; corner < values.size(); ++corner) {
        values[corner] = {getCorner(corner), tangentsOfCorners[corner]};
    }

    splitCorners(values, true);
}

void MeshData3D::recomputeBounds() {
    std::tie(box, sphere) = computeBounds(positions);
}

std::pair<math::Box3D, math::Sphere3D> MeshData3D::computeBounds(std::span<const math::Vec3> points) {
    const math::Box3D bounds = math::Box3D::bounds(points);
    const math::Vec3 center = bounds.getCenter();
    float radius = 0.0F;
    for (const math::Vec3 point : points) {
        radius = std::max(radius, math::Vec3::distance(center, point));
    }

    return {bounds, math::Sphere3D{center, radius}};
}

std::size_t MeshData3D::getCount(Semantic semantic) const noexcept {
    switch (semantic) {
    case Semantic::Position:
        return positions.size();
    case Semantic::Normal:
        return normals.size();
    case Semantic::Tangent:
        return tangents.size();
    case Semantic::Uv0:
        return uv0.size();
    case Semantic::Uv1:
        return uv1.size();
    case Semantic::Color:
        return colors.size();
    case Semantic::Joints:
        return joints.size();
    case Semantic::Weights:
        break;
    }

    return weights.size();
}

void MeshData3D::readValue(Semantic semantic, std::size_t vertex, const std::byte* source) {
    std::array<float, 4> numbers{};
    if (semantic == Semantic::Joints) {
        std::memcpy(joints[vertex].data(), source, getValueSize(semantic));
        return;
    }

    std::memcpy(numbers.data(), source, getValueSize(semantic));
    switch (semantic) {
    case Semantic::Position:
        positions[vertex] = {numbers[0], numbers[1], numbers[2]};
        return;
    case Semantic::Normal:
        normals[vertex] = {numbers[0], numbers[1], numbers[2]};
        return;
    case Semantic::Tangent:
        tangents[vertex] = {numbers[0], numbers[1], numbers[2], numbers[3]};
        return;
    case Semantic::Uv0:
        uv0[vertex] = {numbers[0], numbers[1]};
        return;
    case Semantic::Uv1:
        uv1[vertex] = {numbers[0], numbers[1]};
        return;
    case Semantic::Color:
        colors[vertex] = {numbers[0], numbers[1], numbers[2], numbers[3]};
        return;
    case Semantic::Joints:
    case Semantic::Weights:
        break;
    }

    weights[vertex] = {numbers[0], numbers[1], numbers[2], numbers[3]};
}

void MeshData3D::resizeAttribute(Semantic semantic, std::size_t count) {
    switch (semantic) {
    case Semantic::Position:
        positions.resize(count);
        return;
    case Semantic::Normal:
        normals.resize(count);
        return;
    case Semantic::Tangent:
        tangents.resize(count);
        return;
    case Semantic::Uv0:
        uv0.resize(count);
        return;
    case Semantic::Uv1:
        uv1.resize(count);
        return;
    case Semantic::Color:
        colors.resize(count);
        return;
    case Semantic::Joints:
        joints.resize(count);
        return;
    case Semantic::Weights:
        break;
    }

    weights.resize(count);
}

void MeshData3D::checkFinite() const {
    // clang-format off
    const auto check = [](const auto& values, std::string_view name) {
        for (std::size_t vertex = 0; vertex < values.size(); ++vertex) {
            if (!isFinite(values[vertex])) {
                throw std::invalid_argument(std::format("The attribute \"{}\" of a mesh holds a number that is not finite at vertex {}.", name, vertex + 1));
            }
        }
    };
    // clang-format on
    check(positions, "position");
    check(normals, "normal");
    check(tangents, "tangent");
    check(uv0, "uv0");
    check(uv1, "uv1");
    check(colors, "color");
    check(weights, "weights");
}

bool MeshData3D::isFinite(math::Vec2 value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y);
}

bool MeshData3D::isFinite(math::Vec3 value) noexcept {
    return value.isFinite();
}

bool MeshData3D::isFinite(math::Vec4 value) noexcept {
    return value.isFinite();
}

bool MeshData3D::isFinite(math::Color value) noexcept {
    return std::isfinite(value.r) && std::isfinite(value.g) && std::isfinite(value.b) && std::isfinite(value.a);
}

void MeshData3D::checkSubmeshes(std::span<const Submesh> ranges, std::string_view owner) const {
    const std::size_t indexCount = getIndexCount();
    for (std::size_t place = 0; place < ranges.size(); ++place) {
        const Submesh& range = ranges[place];
        if (range.firstIndex % 3 != 0 || range.indexCount % 3 != 0) {
            throw std::invalid_argument(std::format("The submesh {}{} of a mesh must start at a whole triangle and take whole triangles.", place + 1, owner));
        }

        if (static_cast<std::size_t>(range.firstIndex) + range.indexCount > indexCount) {
            throw std::invalid_argument(std::format("The submesh {}{} of a mesh takes indices past the end of its {} indices.", place + 1, owner, indexCount));
        }
    }
}

void MeshData3D::splitCorners(std::span<const CornerValue> corners, bool tangentsOnly) {
    std::unordered_map<CornerKey3D, std::uint32_t, CornerKey3D::Hash> made;
    made.reserve(corners.size());
    std::vector<std::uint32_t> sources;
    sources.reserve(positions.size());
    std::vector<math::Vec4> values;
    values.reserve(positions.size());
    std::vector<std::uint32_t> rebuilt(corners.size());

    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        const CornerKey3D key = CornerKey3D::ofValue(corners[corner].vertex, corners[corner].value);
        const auto [found, added] = made.try_emplace(key, static_cast<std::uint32_t>(sources.size()));
        if (added) {
            sources.push_back(corners[corner].vertex);
            values.push_back(corners[corner].value);
        }

        rebuilt[corner] = found->second;
    }

    // clang-format off
    const auto remap = [&sources](auto& attribute) {
        if (attribute.empty()) {
            return;
        }

        std::remove_reference_t<decltype(attribute)> moved(sources.size());
        for (std::size_t vertex = 0; vertex < sources.size(); ++vertex) {
            moved[vertex] = attribute[sources[vertex]];
        }

        attribute = std::move(moved);
    };
    // clang-format on
    remap(positions);
    remap(normals);
    remap(tangents);
    remap(uv0);
    remap(uv1);
    remap(colors);
    remap(joints);
    remap(weights);
    for (MorphTarget& target : morphTargets) {
        remap(target.positions);
        remap(target.normals);
        remap(target.tangents);
    }

    if (tangentsOnly) {
        tangents = std::move(values);
    } else {
        normals.resize(values.size());
        for (std::size_t vertex = 0; vertex < values.size(); ++vertex) {
            normals[vertex] = values[vertex].getXyz();
        }

        tangents.clear();
    }

    indices = std::move(rebuilt);
}

} // namespace haylen::graphics3d
