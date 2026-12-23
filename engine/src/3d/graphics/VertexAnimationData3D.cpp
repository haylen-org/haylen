#include "haylen/3d/graphics/VertexAnimationData3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/graphics/VertexAnimationFile3D.hpp"

namespace haylen::graphics3d {

VertexAnimationData3D::Frame VertexAnimationData3D::Frame::fromMesh(const MeshData3D& mesh) {
    Frame frame{.positions = mesh.positions, .normals = mesh.normals};
    frame.tangents.reserve(mesh.tangents.size());
    for (const math::Vec4& tangent : mesh.tangents) {
        frame.tangents.push_back(tangent.getXyz());
    }

    return frame;
}

float VertexAnimationData3D::Clip::getDuration() const noexcept {
    return static_cast<float>(loop ? frameCount : frameCount - 1) / framesPerSecond;
}

VertexAnimationData3D VertexAnimationData3D::fromFrames(const MeshData3D& mesh, std::span<const Sequence> sequences, std::vector<std::optional<std::size_t>> materials) {
    mesh.validate();
    checkSequences(mesh, sequences);

    VertexAnimationData3D result;
    result.mesh = mesh;
    result.mesh.joints.clear();
    result.mesh.weights.clear();
    result.mesh.morphTargets.clear();
    result.materials = std::move(materials);
    result.fitMaterials();

    std::size_t frames = 0;
    result.box = {sequences.front().frames.front().positions.front(), sequences.front().frames.front().positions.front()};
    for (const Sequence& sequence : sequences) {
        result.clips.push_back({.name = sequence.name, .firstFrame = static_cast<std::uint32_t>(frames), .frameCount = static_cast<std::uint32_t>(sequence.frames.size()), .framesPerSecond = sequence.framesPerSecond, .loop = sequence.loop});
        frames += sequence.frames.size();
        for (const Frame& frame : sequence.frames) {
            result.box = result.box.merged(math::Box3D::bounds(frame.positions));
        }
    }

    // The size of the box divides every place, so it stays finite.
    const math::Vec3 size = result.box.getSize();
    if (!std::isfinite(size.x) || !std::isfinite(size.y) || !std::isfinite(size.z)) {
        throw std::invalid_argument("The frames of a vertex animation reach too far apart to pack. Keep every frame near the origin of the mesh.");
    }

    result.texels.reserve(frames * mesh.getVertexCount() * result.getVertexTexels() * 4);
    for (const Sequence& sequence : sequences) {
        for (const Frame& frame : sequence.frames) {
            for (std::size_t vertex = 0; vertex < mesh.getVertexCount(); ++vertex) {
                result.packVertex(frame, vertex);
            }
        }
    }

    result.placeMesh();
    return result;
}

void VertexAnimationData3D::checkSize(std::size_t frames, std::size_t vertices, bool tangents) {
    const std::size_t each = vertices * (tangents ? 3 : 2);
    if (each > 0 && frames > kMaxTexels / each) {
        throw std::invalid_argument(std::format("A vertex animation of {} vertices holds at most {} frames, but its clips have {}. Bake fewer clips, a lower rate or a mesh with fewer vertices.", vertices, kMaxTexels / each, frames));
    }
}

void VertexAnimationData3D::checkSequences(const MeshData3D& mesh, std::span<const Sequence> sequences) {
    if (sequences.empty() || sequences.size() > kMaxClips) {
        throw std::invalid_argument(std::format("A vertex animation takes 1 to {} clips, not {}.", kMaxClips, sequences.size()));
    }

    std::size_t frames = 0;
    for (std::size_t index = 0; index < sequences.size(); ++index) {
        const Sequence& sequence = sequences[index];
        if (sequence.name.empty()) {
            throw std::invalid_argument(std::format("The clip {} of a vertex animation has no name.", index + 1));
        }
        if (std::ranges::any_of(sequences.first(index), [&sequence](const Sequence& other) { return other.name == sequence.name; })) {
            throw std::invalid_argument(std::format("A vertex animation has two clips named \"{}\". Give each clip a name of its own.", sequence.name));
        }
        if (sequence.name.size() > VertexAnimationFile3D::kMaxName) {
            throw std::invalid_argument(std::format("The name of the clip {} of a vertex animation is longer than {} bytes.", index + 1, VertexAnimationFile3D::kMaxName));
        }
        if (sequence.frames.empty()) {
            throw std::invalid_argument(std::format("The clip \"{}\" of a vertex animation has no frames.", sequence.name));
        }
        if (!std::isfinite(sequence.framesPerSecond) || sequence.framesPerSecond <= 0.0F) {
            throw std::invalid_argument(std::format("The clip \"{}\" of a vertex animation needs a finite number of frames per second above 0.", sequence.name));
        }

        frames += sequence.frames.size();
        for (const Frame& frame : sequence.frames) {
            checkFrame(mesh, sequence, frame);
        }
    }

    checkSize(frames, mesh.getVertexCount(), !mesh.tangents.empty());
}

void VertexAnimationData3D::checkFrame(const MeshData3D& mesh, const Sequence& sequence, const Frame& frame) {
    const std::size_t count = mesh.getVertexCount();
    if (frame.positions.size() != count || (!mesh.normals.empty() && frame.normals.size() != count) || (!mesh.tangents.empty() && frame.tangents.size() != count)) {
        throw std::invalid_argument(std::format("A frame of the clip \"{}\" of a vertex animation has other vertices than its mesh. Give every frame the {} vertices of the mesh, with the normals and the tangents that the mesh has.", sequence.name, count));
    }

    for (const std::vector<math::Vec3>* values : {&frame.positions, &frame.normals, &frame.tangents}) {
        if (std::ranges::any_of(*values, [](const math::Vec3& value) { return !std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z); })) {
            throw std::invalid_argument(std::format("A frame of the clip \"{}\" of a vertex animation holds a number that is not finite.", sequence.name));
        }
    }
}

void VertexAnimationData3D::fitMaterials() {
    std::size_t slots = 0;
    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        slots = std::max(slots, static_cast<std::size_t>(submesh.material) + 1);
    }

    if (slots > kMaxMaterials) {
        throw std::invalid_argument(std::format("The mesh of a vertex animation takes at most {} material slots, but its submeshes name {}.", kMaxMaterials, slots));
    }

    if (materials.empty()) {
        materials.resize(slots);
    } else if (materials.size() != slots) {
        throw std::invalid_argument(std::format("The mesh of a vertex animation has {} material slots, but {} materials name theirs.", slots, materials.size()));
    }
}

void VertexAnimationData3D::placeMesh() {
    for (std::size_t vertex = 0; vertex < mesh.getVertexCount(); ++vertex) {
        const Vertex placed = readVertex(0, vertex);
        mesh.positions[vertex] = placed.position;
        if (!mesh.normals.empty()) {
            mesh.normals[vertex] = placed.normal;
        }
        if (!mesh.tangents.empty()) {
            mesh.tangents[vertex] = math::Vec4::fromVec3(placed.tangent, mesh.tangents[vertex].w);
        }
    }

    mesh.box = box;
    mesh.sphere = {box.getCenter(), box.getHalfExtents().getLength()};
}

void VertexAnimationData3D::packVertex(const Frame& frame, std::size_t vertex) {
    const math::Vec3 size = box.getSize();
    const math::Vec3 position = frame.positions[vertex];
    packPlace(position.x, box.min.x, size.x);
    packPlace(position.y, box.min.y, size.y);
    packPlace(position.z, box.min.z, size.z);
    packDirection(mesh.normals.empty() ? math::Vec3::up() : frame.normals[vertex]);
    if (!mesh.tangents.empty()) {
        packDirection(frame.tangents[vertex]);
        texels.insert(texels.end(), 2, 0);
    }
}

void VertexAnimationData3D::packPlace(float value, float low, float size) {
    const float share = size > 0.0F ? std::clamp((value - low) / size, 0.0F, 1.0F) : 0.0F;
    const auto step = static_cast<std::uint32_t>(std::lround(share * kPlaceSteps));
    texels.push_back(static_cast<std::uint8_t>(step >> 8U));
    texels.push_back(static_cast<std::uint8_t>(step & 0xFFU));
}

// The lower half of the octahedron folds over the edges of its upper half, and a direction without a length points up.
void VertexAnimationData3D::packDirection(math::Vec3 direction) {
    const float sum = std::fabs(direction.x) + std::fabs(direction.y) + std::fabs(direction.z);
    const math::Vec3 flat = sum > 0.0F ? direction / sum : math::Vec3::up();
    float across = flat.x;
    float along = flat.y;
    if (flat.z < 0.0F) {
        across = (1.0F - std::fabs(flat.y)) * (flat.x >= 0.0F ? 1.0F : -1.0F);
        along = (1.0F - std::fabs(flat.x)) * (flat.y >= 0.0F ? 1.0F : -1.0F);
    }

    for (const float side : {across, along}) {
        texels.push_back(static_cast<std::uint8_t>(std::lround(std::clamp(side, -1.0F, 1.0F) * kDirectionSteps + kDirectionSteps)));
    }
}

math::Vec3 VertexAnimationData3D::readDirection(const std::uint8_t* bytes) {
    const float across = (static_cast<float>(bytes[0]) - kDirectionSteps) / kDirectionSteps;
    const float along = (static_cast<float>(bytes[1]) - kDirectionSteps) / kDirectionSteps;
    const float height = 1.0F - std::fabs(across) - std::fabs(along);
    const float fold = std::max(-height, 0.0F);
    return math::Vec3{across + (across >= 0.0F ? -fold : fold), along + (along >= 0.0F ? -fold : fold), height}.getNormalized();
}

VertexAnimationData3D::Vertex VertexAnimationData3D::readVertex(std::size_t frame, std::size_t vertex) const {
    const std::uint8_t* bytes = texels.data() + (frame * mesh.getVertexCount() + vertex) * getVertexTexels() * 4;
    const math::Vec3 size = box.getSize();
    // clang-format off
    const auto readPlace = [bytes](std::size_t axis, float low, float length) {
        const auto step = static_cast<std::uint32_t>(bytes[axis * 2]) << 8U | bytes[axis * 2 + 1];
        return low + static_cast<float>(step) / kPlaceSteps * length;
    };
    // clang-format on

    Vertex result{.position = {readPlace(0, box.min.x, size.x), readPlace(1, box.min.y, size.y), readPlace(2, box.min.z, size.z)}};
    if (!mesh.normals.empty()) {
        result.normal = readDirection(bytes + 6);
    }
    if (!mesh.tangents.empty()) {
        result.tangent = readDirection(bytes + 8);
    }

    return result;
}

VertexAnimationData3D::Vertex VertexAnimationData3D::sample(std::size_t clip, float seconds, std::size_t vertex) const {
    if (clip >= clips.size() || vertex >= mesh.getVertexCount()) {
        throw std::out_of_range("The vertex animation has no such clip or vertex.");
    }
    if (!std::isfinite(seconds)) {
        throw std::invalid_argument("A vertex animation samples at a finite number of seconds.");
    }

    const Clip& played = clips[clip];
    const auto count = static_cast<double>(played.frameCount);
    double place = static_cast<double>(seconds) * static_cast<double>(played.framesPerSecond);
    if (played.loop) {
        place = std::fmod(place, count);
        place += place < 0.0 ? count : 0.0;
    } else {
        place = std::clamp(place, 0.0, count - 1.0);
    }

    const std::uint32_t from = std::min(static_cast<std::uint32_t>(place), played.frameCount - 1);
    const std::uint32_t after = played.loop ? 0 : from;
    const std::uint32_t to = from + 1 < played.frameCount ? from + 1 : after;
    const auto blend = static_cast<float>(place - static_cast<double>(from));

    const Vertex first = readVertex(played.firstFrame + from, vertex);
    const Vertex second = readVertex(played.firstFrame + to, vertex);
    const math::Vec3 normal = math::Vec3::lerp(first.normal, second.normal, blend);
    const math::Vec3 tangent = math::Vec3::lerp(first.tangent, second.tangent, blend);
    return {.position = math::Vec3::lerp(first.position, second.position, blend), .normal = normal.isZero() ? normal : normal.getNormalized(), .tangent = tangent.isZero() ? tangent : tangent.getNormalized()};
}

std::vector<std::uint8_t> VertexAnimationData3D::encode() const {
    return VertexAnimationFile3D::encode(*this);
}

VertexAnimationData3D VertexAnimationData3D::decode(std::span<const std::uint8_t> bytes, std::string_view file) {
    return VertexAnimationFile3D::decode(bytes, file);
}

} // namespace haylen::graphics3d
