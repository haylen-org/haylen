#include "3d/graphics/VertexAnimationFile3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "content/format/BinaryReader.hpp"
#include "content/format/BinaryWriter.hpp"

namespace haylen::graphics3d {

void VertexAnimationFile3D::writeFloat(content::BinaryWriter& writer, float value) {
    writer.write(std::bit_cast<std::uint32_t>(value));
}

void VertexAnimationFile3D::writeCount(content::BinaryWriter& writer, std::size_t value) {
    writer.write(static_cast<std::uint32_t>(value));
}

void VertexAnimationFile3D::writeSubmeshes(content::BinaryWriter& writer, std::span<const MeshData3D::Submesh> submeshes) {
    writeCount(writer, submeshes.size());
    for (const MeshData3D::Submesh& submesh : submeshes) {
        writer.write(submesh.firstIndex).write(submesh.indexCount).write(submesh.material);
    }
}

void VertexAnimationFile3D::writeMesh(content::BinaryWriter& writer, const MeshData3D& mesh) {
    std::uint8_t attributes = 0;
    attributes |= mesh.normals.empty() ? std::uint8_t{0} : kNormals;
    attributes |= mesh.tangents.empty() ? std::uint8_t{0} : kTangents;
    attributes |= mesh.uv0.empty() ? std::uint8_t{0} : kUv0;
    attributes |= mesh.uv1.empty() ? std::uint8_t{0} : kUv1;
    attributes |= mesh.colors.empty() ? std::uint8_t{0} : kColors;
    writer.write(attributes);
    writeCount(writer, mesh.getVertexCount());

    // The frames hold the directions of the tangents, so the mesh keeps the handedness alone.
    for (const math::Vec4& tangent : mesh.tangents) {
        writer.write(static_cast<std::uint8_t>(tangent.w < 0.0F));
    }
    for (const std::vector<math::Vec2>* coordinates : {&mesh.uv0, &mesh.uv1}) {
        for (const math::Vec2& coordinate : *coordinates) {
            writeFloat(writer, coordinate.x);
            writeFloat(writer, coordinate.y);
        }
    }
    for (const math::Color& color : mesh.colors) {
        for (const float channel : {color.r, color.g, color.b, color.a}) {
            writeFloat(writer, channel);
        }
    }

    writeCount(writer, mesh.indices.size());
    for (const std::uint32_t index : mesh.indices) {
        writer.write(index);
    }

    writeSubmeshes(writer, mesh.submeshes);
    writeCount(writer, mesh.lods.size());
    for (const MeshData3D::Lod& lod : mesh.lods) {
        writeFloat(writer, lod.screenSize);
        writeSubmeshes(writer, lod.submeshes);
    }
}

std::vector<std::uint8_t> VertexAnimationFile3D::encode(const VertexAnimationData3D& animation) {
    content::BinaryWriter writer;
    writer.write(kMagic).write(kVersion);
    writeMesh(writer, animation.mesh);

    writeCount(writer, animation.materials.size());
    for (const std::optional<std::size_t>& material : animation.materials) {
        writer.write(material ? static_cast<std::uint32_t>(*material) : kNoMaterial);
    }

    writeCount(writer, animation.clips.size());
    for (const VertexAnimationData3D::Clip& clip : animation.clips) {
        writer.writeString(clip.name).write(clip.frameCount);
        writeFloat(writer, clip.framesPerSecond);
        writer.write(static_cast<std::uint8_t>(clip.loop));
    }

    for (const math::Vec3& corner : {animation.box.min, animation.box.max}) {
        writeFloat(writer, corner.x);
        writeFloat(writer, corner.y);
        writeFloat(writer, corner.z);
    }

    writer.writeBytes(animation.texels);
    return writer.take();
}

float VertexAnimationFile3D::readFinite(content::BinaryReader& reader) {
    const auto value = std::bit_cast<float>(reader.read<std::uint32_t>());
    if (!std::isfinite(value)) {
        reader.fail();
    }

    return value;
}

bool VertexAnimationFile3D::readFlag(content::BinaryReader& reader) {
    const auto value = reader.read<std::uint8_t>();
    if (value > 1) {
        reader.fail();
    }

    return value == 1;
}

std::size_t VertexAnimationFile3D::readCount(content::BinaryReader& reader, std::size_t itemSize) {
    const std::size_t count = reader.read<std::uint32_t>();
    if (count > reader.getRemaining() / itemSize) {
        reader.fail();
    }

    return count;
}

std::vector<MeshData3D::Submesh> VertexAnimationFile3D::readSubmeshes(content::BinaryReader& reader) {
    std::vector<MeshData3D::Submesh> submeshes(readCount(reader, 12));
    for (MeshData3D::Submesh& submesh : submeshes) {
        submesh.firstIndex = reader.read<std::uint32_t>();
        submesh.indexCount = reader.read<std::uint32_t>();
        submesh.material = reader.read<std::uint32_t>();
    }

    return submeshes;
}

// Every frame holds eight bytes or more for each vertex, so the count of the vertices stays within the bytes that remain.
MeshData3D VertexAnimationFile3D::readMesh(content::BinaryReader& reader) {
    const auto attributes = reader.read<std::uint8_t>();
    if (attributes > (kNormals | kTangents | kUv0 | kUv1 | kColors)) {
        reader.fail();
    }

    MeshData3D mesh;
    const std::size_t vertices = readCount(reader, 8);
    mesh.positions.resize(vertices);
    if ((attributes & kNormals) != 0) {
        mesh.normals.resize(vertices);
    }
    if ((attributes & kTangents) != 0) {
        mesh.tangents.resize(vertices);
        for (math::Vec4& tangent : mesh.tangents) {
            tangent.w = readFlag(reader) ? -1.0F : 1.0F;
        }
    }

    for (const auto& [flag, coordinates] : {std::pair{kUv0, &mesh.uv0}, std::pair{kUv1, &mesh.uv1}}) {
        if ((attributes & flag) != 0) {
            coordinates->resize(vertices);
            for (math::Vec2& coordinate : *coordinates) {
                coordinate.x = readFinite(reader);
                coordinate.y = readFinite(reader);
            }
        }
    }
    if ((attributes & kColors) != 0) {
        mesh.colors.resize(vertices);
        for (math::Color& color : mesh.colors) {
            for (float* channel : {&color.r, &color.g, &color.b, &color.a}) {
                *channel = readFinite(reader);
            }
        }
    }

    mesh.indices.resize(readCount(reader, 4));
    for (std::uint32_t& index : mesh.indices) {
        index = reader.read<std::uint32_t>();
    }

    mesh.submeshes = readSubmeshes(reader);
    const std::size_t lods = readCount(reader, 8);
    mesh.lods.reserve(lods);
    for (std::size_t level = 0; level < lods; ++level) {
        const float screenSize = readFinite(reader);
        mesh.lods.push_back({.screenSize = screenSize, .submeshes = readSubmeshes(reader)});
    }

    try {
        mesh.validate();
    } catch (const std::invalid_argument&) {
        reader.fail();
    }

    return mesh;
}

void VertexAnimationFile3D::readClips(content::BinaryReader& reader, VertexAnimationData3D& animation) {
    const std::size_t count = readCount(reader, 11);
    if (count == 0 || count > VertexAnimationData3D::kMaxClips) {
        reader.fail();
    }

    std::size_t frames = 0;
    for (std::size_t index = 0; index < count; ++index) {
        VertexAnimationData3D::Clip clip;
        clip.name = reader.readString(kMaxName);
        clip.firstFrame = static_cast<std::uint32_t>(frames);
        clip.frameCount = reader.read<std::uint32_t>();
        clip.framesPerSecond = readFinite(reader);
        clip.loop = readFlag(reader);
        const bool repeated = std::ranges::find(animation.clips, clip.name, &VertexAnimationData3D::Clip::name) != animation.clips.end();
        if (clip.name.empty() || repeated || clip.frameCount == 0 || clip.frameCount > VertexAnimationData3D::kMaxTexels - frames || clip.framesPerSecond <= 0.0F) {
            reader.fail();
        }

        frames += clip.frameCount;
        animation.clips.push_back(std::move(clip));
    }
}

void VertexAnimationFile3D::readBox(content::BinaryReader& reader, VertexAnimationData3D& animation) {
    for (math::Vec3* corner : {&animation.box.min, &animation.box.max}) {
        corner->x = readFinite(reader);
        corner->y = readFinite(reader);
        corner->z = readFinite(reader);
    }

    const math::Vec3 size = animation.box.getSize();
    if (!std::isfinite(size.x) || !std::isfinite(size.y) || !std::isfinite(size.z) || size.x < 0.0F || size.y < 0.0F || size.z < 0.0F) {
        reader.fail();
    }
}

// The count of the frames and that of the vertices are each within the most texels, so their product fits 64 bits.
void VertexAnimationFile3D::readTexels(content::BinaryReader& reader, VertexAnimationData3D& animation) {
    const VertexAnimationData3D::Clip& last = animation.clips.back();
    const std::uint64_t frames = std::uint64_t{last.firstFrame} + last.frameCount;
    const std::uint64_t vertices = animation.mesh.getVertexCount();
    if (vertices > VertexAnimationData3D::kMaxTexels || frames * vertices > VertexAnimationData3D::kMaxTexels) {
        reader.fail();
    }

    const std::uint64_t texels = frames * vertices * animation.getVertexTexels();
    if (texels > VertexAnimationData3D::kMaxTexels || texels * 4 != reader.getRemaining()) {
        reader.fail();
    }

    const std::span<const std::uint8_t> bytes = reader.readBytes(static_cast<std::size_t>(texels) * 4);
    animation.texels.assign(bytes.begin(), bytes.end());
}

VertexAnimationData3D VertexAnimationFile3D::decode(std::span<const std::uint8_t> bytes, std::string_view file) {
    content::BinaryReader reader(bytes, content::Error::Code::UnsupportedFormat, std::format("The vertex animation \"{}\"", file));
    if (reader.read<std::uint32_t>() != kMagic || reader.read<std::uint32_t>() != kVersion) {
        reader.fail();
    }

    VertexAnimationData3D animation;
    animation.mesh = readMesh(reader);
    animation.materials.resize(readCount(reader, 4));
    for (std::optional<std::size_t>& material : animation.materials) {
        const auto place = reader.read<std::uint32_t>();
        material = place == kNoMaterial ? std::nullopt : std::optional<std::size_t>(place);
    }

    try {
        animation.fitMaterials();
    } catch (const std::invalid_argument&) {
        reader.fail();
    }

    readClips(reader, animation);
    readBox(reader, animation);
    readTexels(reader, animation);
    animation.placeMesh();
    return animation;
}

} // namespace haylen::graphics3d
