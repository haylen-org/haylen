#include "haylen/3d/graphics/MeshData3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>

#include "3d/graphics/CornerKey3D.hpp"
#include "3d/graphics/TangentSpace3D.hpp"
#include "3d/graphics/VertexCodec3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

MeshData3D MeshData3D::fromGeometry(procedural3d::Geometry3D geometry) {
    MeshData3D data;
    data.positions = std::move(geometry.positions);
    data.normals = std::move(geometry.normals);
    data.uv0 = std::move(geometry.uvs);
    data.colors = std::move(geometry.colors);
    data.indices = std::move(geometry.indices);
    data.submeshes.reserve(geometry.groups.size());
    for (const procedural3d::Geometry3D::Group& group : geometry.groups) {
        data.submeshes.push_back({group.firstIndex, group.indexCount, group.material});
    }

    if (!data.positions.empty()) {
        data.recomputeBounds();
    }

    return data;
}

gpu::Device::VertexFormat MeshData3D::getVertexFormat(Semantic semantic, Format format) {
    const std::array<std::optional<gpu::Device::VertexFormat>, 6>& row = kVertexFormats[static_cast<std::size_t>(semantic)];
    if (const std::optional<gpu::Device::VertexFormat> found = row[static_cast<std::size_t>(format)]) {
        return *found;
    }

    std::vector<std::string> taken;
    for (const auto& [name, value] : core::EnumNames<Format>::kNames) {
        if (row[static_cast<std::size_t>(value)]) {
            taken.push_back(std::format("\"{}\"", name));
        }
    }

    std::string list = taken.front();
    for (std::size_t place = 1; place < taken.size(); ++place) {
        list += (place + 1 == taken.size() ? " and " : ", ") + taken[place];
    }

    throw std::invalid_argument(std::format("The attribute \"{}\" of a mesh takes the formats {}, not \"{}\".", core::EnumNames<Semantic>::name(semantic), list, core::EnumNames<Format>::name(format)));
}

std::size_t MeshData3D::getValueSize(Semantic semantic, Format format) {
    return static_cast<std::size_t>(gpu::Device::getSize(getVertexFormat(semantic, format)));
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
        if (stream.offset + getValueSize(stream.semantic, stream.format) > stride) {
            throw std::invalid_argument(std::format("The attribute \"{}\" of a mesh lies past the end of each vertex of {} bytes.", core::EnumNames<Semantic>::name(stream.semantic), stride));
        }
    }

    const std::size_t count = bytes.size() / stride;
    for (const VertexStream& stream : streams) {
        resizeAttribute(stream.semantic, count);
        for (std::size_t vertex = 0; vertex < count; ++vertex) {
            setValue(stream.semantic, vertex, VertexCodec3D::read(stream.semantic, stream.format, bytes.data() + vertex * stride + stream.offset));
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
        if (!(lod.screenSize >= 0.0F && lod.screenSize < above)) {
            throw std::invalid_argument("The levels of detail of a mesh must have screen sizes from 0 to below 1, each below the one before it.");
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

    // A mesh without indices draws its vertices in order, so the vertices of a mesh without triangles go with them.
    if (kept.empty()) {
        *this = {};
        return removed;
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

std::vector<std::uint32_t> MeshData3D::findFirstVertices() const {
    // An open table of twice as many places as vertices or more, since every mesh that reaches the GPU goes through it.
    constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();
    const int bits = std::bit_width(positions.size()) + 1;
    std::vector<std::uint32_t> table(std::size_t{1} << static_cast<unsigned>(bits), kNone);
    std::vector<std::uint32_t> firstVertices(positions.size());
    for (std::uint32_t vertex = 0; vertex < firstVertices.size(); ++vertex) {
        const CornerKey3D key = CornerKey3D::ofPosition(positions[vertex]);
        const std::uint64_t spread = static_cast<std::uint64_t>(CornerKey3D::Hash{}(key)) * 0x9E3779B97F4A7C15ULL;
        std::size_t place = static_cast<std::size_t>(spread >> static_cast<unsigned>(64 - bits));
        while (table[place] != kNone && CornerKey3D::ofPosition(positions[table[place]]) != key) {
            place = (place + 1) % table.size();
        }

        if (table[place] == kNone) {
            table[place] = vertex;
        }

        firstVertices[vertex] = table[place];
    }

    return firstVertices;
}

std::vector<math::Vec3> MeshData3D::makeContourNormals() const {
    validate();

    // The cosine of the angle within which two normals count as one.
    constexpr float kSameNormal = 0.9999F;
    const std::vector<std::uint32_t> firstVertices = findFirstVertices();
    bool split = normals.empty();
    for (std::size_t vertex = 0; vertex < normals.size() && !split; ++vertex) {
        const math::Vec3 normal = normals[vertex];
        const math::Vec3 first = normals[firstVertices[vertex]];
        split = math::Vec3::dot(normal, first) < kSameNormal * normal.getLength() * first.getLength();
    }

    if (!split) {
        return {};
    }

    std::vector<math::Vec3> sums(positions.size());
    for (std::size_t corner = 0; corner + 2 < getIndexCount(); corner += 3) {
        const std::array<std::uint32_t, 3> vertices{firstVertices[getCorner(corner)], firstVertices[getCorner(corner + 1)], firstVertices[getCorner(corner + 2)]};
        const std::array<math::Vec3, 3> points{positions[vertices[0]], positions[vertices[1]], positions[vertices[2]]};
        const math::Vec3 face = math::Vec3::cross(points[1] - points[0], points[2] - points[0]);
        const float area = face.getLength();
        if (!(area > 0.0F)) {
            continue;
        }

        for (std::size_t index = 0; index < 3; ++index) {
            const math::Vec3 toNext = points[(index + 1) % 3] - points[index];
            const math::Vec3 toPrevious = points[(index + 2) % 3] - points[index];
            sums[vertices[index]] += face / area * std::atan2(area, math::Vec3::dot(toNext, toPrevious));
        }
    }

    // The faces around a position cancel out where the mesh holds both sides of a thin sheet, whose vertices keep the normals of their own sides.
    std::vector<math::Vec3> result(positions.size());
    for (std::size_t vertex = 0; vertex < result.size(); ++vertex) {
        const math::Vec3 sum = sums[firstVertices[vertex]];
        const float length = sum.getLength();
        if (length > 1e-4F) {
            result[vertex] = sum / length;
        } else if (!normals.empty() && !normals[vertex].isZero()) {
            result[vertex] = normals[vertex].getNormalized();
        } else {
            result[vertex] = math::Vec3::up();
        }
    }

    return result;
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
std::vector<std::uint32_t> MeshData3D::generateNormals(float smoothingAngle) {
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

        // Every face around the position together, which a corner without a face of its own takes, as every corner does at an angle that smooths every edge.
        math::Vec3 whole{};
        for (std::size_t member = groupBegin; member < groupEnd; ++member) {
            whole = whole + units[order[member] / 3] * angles[order[member]];
        }

        for (std::size_t member = groupBegin; member < groupEnd; ++member) {
            const std::uint32_t corner = order[member];
            const math::Vec3 own = units[corner / 3];
            const bool takesEvery = own.isZero() || threshold <= -1.0F;
            math::Vec3 sum = takesEvery ? whole : math::Vec3{};
            for (std::size_t other = groupBegin; !takesEvery && other < groupEnd; ++other) {
                const math::Vec3 face = units[order[other] / 3];
                if (!face.isZero() && math::Vec3::dot(own, face) >= threshold) {
                    sum = sum + face * angles[order[other]];
                }
            }

            const math::Vec3 normal = sum.isZero() ? math::Vec3::up() : sum / sum.getLength();
            values[corner] = {getCorner(corner), math::Vec4::fromVec3(normal, 0.0F)};
        }

        groupBegin = groupEnd;
    }

    return splitCorners(values, false);
}

std::vector<std::uint32_t> MeshData3D::generateTangents() {
    validate();
    if (normals.empty() || uv0.empty()) {
        throw std::invalid_argument("The tangents of a mesh come from its normals and its first texture coordinates, so the mesh needs both.");
    }

    const std::vector<math::Vec4> tangentsOfCorners = TangentSpace3D::compute(*this);
    std::vector<CornerValue> values(tangentsOfCorners.size());
    for (std::size_t corner = 0; corner < values.size(); ++corner) {
        values[corner] = {getCorner(corner), tangentsOfCorners[corner]};
    }

    return splitCorners(values, true);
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
        return weights.size();
    case Semantic::Barycentric:
        break;
    }

    return barycentrics.size();
}

std::size_t MeshData3D::getComponentCount(Semantic semantic) noexcept {
    switch (semantic) {
    case Semantic::Position:
    case Semantic::Normal:
    case Semantic::Barycentric:
        return 3;
    case Semantic::Uv0:
    case Semantic::Uv1:
        return 2;
    case Semantic::Tangent:
    case Semantic::Color:
    case Semantic::Joints:
    case Semantic::Weights:
        break;
    }

    return 4;
}

void MeshData3D::setValues(Semantic semantic, std::span<const float> numbers) {
    const std::size_t components = getComponentCount(semantic);
    if (numbers.size() % components != 0) {
        throw std::invalid_argument(std::format("The attribute \"{}\" of a mesh takes {} numbers for each vertex, but {} numbers make no whole vertices.", core::EnumNames<Semantic>::name(semantic), components, numbers.size()));
    }

    // The joints of a skin are whole numbers of 16 bits.
    if (semantic == Semantic::Joints && std::ranges::any_of(numbers, [](float joint) { return !(joint >= 0.0F && joint <= 65535.0F); })) {
        throw std::invalid_argument("The joints of a mesh go from 0 to 65535.");
    }

    resizeAttribute(semantic, numbers.size() / components);
    for (std::size_t vertex = 0; vertex < numbers.size() / components; ++vertex) {
        std::array<float, 4> value{};
        std::ranges::copy(numbers.subspan(vertex * components, components), value.begin());
        setValue(semantic, vertex, value);
    }
}

std::array<float, 4> MeshData3D::getValue(Semantic semantic, std::size_t vertex) const noexcept {
    switch (semantic) {
    case Semantic::Position:
        return {positions[vertex].x, positions[vertex].y, positions[vertex].z};
    case Semantic::Normal:
        return {normals[vertex].x, normals[vertex].y, normals[vertex].z};
    case Semantic::Tangent:
        return {tangents[vertex].x, tangents[vertex].y, tangents[vertex].z, tangents[vertex].w};
    case Semantic::Uv0:
        return {uv0[vertex].x, uv0[vertex].y};
    case Semantic::Uv1:
        return {uv1[vertex].x, uv1[vertex].y};
    case Semantic::Color:
        return {colors[vertex].r, colors[vertex].g, colors[vertex].b, colors[vertex].a};
    case Semantic::Joints:
        return {static_cast<float>(joints[vertex][0]), static_cast<float>(joints[vertex][1]), static_cast<float>(joints[vertex][2]), static_cast<float>(joints[vertex][3])};
    case Semantic::Weights:
        return {weights[vertex].x, weights[vertex].y, weights[vertex].z, weights[vertex].w};
    case Semantic::Barycentric:
        break;
    }

    return {barycentrics[vertex].x, barycentrics[vertex].y, barycentrics[vertex].z};
}

void MeshData3D::setValue(Semantic semantic, std::size_t vertex, const std::array<float, 4>& value) noexcept {
    switch (semantic) {
    case Semantic::Position:
        positions[vertex] = {value[0], value[1], value[2]};
        return;
    case Semantic::Normal:
        normals[vertex] = {value[0], value[1], value[2]};
        return;
    case Semantic::Tangent:
        tangents[vertex] = {value[0], value[1], value[2], value[3]};
        return;
    case Semantic::Uv0:
        uv0[vertex] = {value[0], value[1]};
        return;
    case Semantic::Uv1:
        uv1[vertex] = {value[0], value[1]};
        return;
    case Semantic::Color:
        colors[vertex] = {value[0], value[1], value[2], value[3]};
        return;
    case Semantic::Joints:
        joints[vertex] = {static_cast<std::uint16_t>(value[0]), static_cast<std::uint16_t>(value[1]), static_cast<std::uint16_t>(value[2]), static_cast<std::uint16_t>(value[3])};
        return;
    case Semantic::Weights:
        weights[vertex] = {value[0], value[1], value[2], value[3]};
        return;
    case Semantic::Barycentric:
        break;
    }

    barycentrics[vertex] = {value[0], value[1], value[2]};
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
        weights.resize(count);
        return;
    case Semantic::Barycentric:
        break;
    }

    barycentrics.resize(count);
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
    check(barycentrics, "barycentric");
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

        if (std::uint64_t{range.firstIndex} + range.indexCount > indexCount) {
            throw std::invalid_argument(std::format("The submesh {}{} of a mesh takes indices past the end of its {} indices.", place + 1, owner, indexCount));
        }
    }
}

std::vector<std::uint32_t> MeshData3D::splitCorners(std::span<const CornerValue> corners, bool tangentsOnly) {
    const std::size_t count = positions.size();
    std::vector<std::uint32_t> sources(count);
    std::iota(sources.begin(), sources.end(), 0U);

    // A vertex that no triangle takes keeps the value it has, and a value along an axis where the mesh had none.
    std::vector<math::Vec4> values(count, tangentsOnly ? math::Vec4{1.0F, 0.0F, 0.0F, 1.0F} : math::Vec4::fromVec3(math::Vec3::up(), 0.0F));
    if (tangentsOnly && !tangents.empty()) {
        values = tangents;
    } else if (!tangentsOnly && !normals.empty()) {
        std::ranges::transform(normals, values.begin(), [](math::Vec3 normal) { return math::Vec4::fromVec3(normal, 0.0F); });
    }

    std::vector<bool> taken(count, false);
    std::unordered_map<CornerKey3D, std::uint32_t, CornerKey3D::Hash> made;
    made.reserve(corners.size());
    std::vector<std::uint32_t> rebuilt(corners.size());
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        const auto& [vertex, value] = corners[corner];
        const std::uint32_t place = taken[vertex] ? static_cast<std::uint32_t>(sources.size()) : vertex;
        const auto [found, added] = made.try_emplace(CornerKey3D::ofValue(vertex, value), place);
        rebuilt[corner] = found->second;
        if (!added) {
            continue;
        }

        if (taken[vertex]) {
            sources.push_back(vertex);
            values.push_back(value);
        } else {
            taken[vertex] = true;
            values[vertex] = value;
        }
    }

    // clang-format off
    const auto extend = [added = std::span(sources).subspan(count)](auto& attribute) {
        if (attribute.empty()) {
            return;
        }

        attribute.reserve(attribute.size() + added.size());
        for (const std::uint32_t source : added) {
            attribute.push_back(attribute[source]);
        }
    };
    // clang-format on
    extend(positions);
    extend(normals);
    extend(tangents);
    extend(uv0);
    extend(uv1);
    extend(colors);
    extend(joints);
    extend(weights);
    extend(barycentrics);
    for (MorphTarget& target : morphTargets) {
        extend(target.positions);
        extend(target.normals);
        extend(target.tangents);
    }

    if (tangentsOnly) {
        tangents = std::move(values);
    } else {
        normals.resize(values.size());
        std::ranges::transform(values, normals.begin(), &math::Vec4::getXyz);
        tangents.clear();
    }

    indices = std::move(rebuilt);
    return sources;
}

} // namespace haylen::graphics3d
