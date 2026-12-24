#include "3d/gltf/PointSource.hpp"

#include <algorithm>
#include <cstddef>
#include <map>
#include <utility>

#include "3d/gltf/BufferTrimmer.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::gltf {

PointSource::PointSource(const Document& document, const Mesh::Primitive& primitive, std::span<const MeshSource::File> bufferFiles) {
    file.file = document.file;

    // Only the buffers of the points come along, each once, and each attribute takes a view of its own, so the bytes that a read brings are those of its points, also where the attributes share a view.
    Mesh::Primitive& points = file.meshes.emplace_back().primitives.emplace_back();
    points.mode = Mesh::Primitive::Mode::Points;
    std::map<std::size_t, std::size_t> taken;
    for (const Mesh::Attribute& attribute : primitive.attributes) {
        if (!draws(attribute)) {
            continue;
        }

        Accessor accessor = document.accessors[attribute.accessor];
        BufferView view = document.bufferViews[*accessor.bufferView];
        const auto [place, added] = taken.try_emplace(view.buffer, file.buffers.size());
        if (added) {
            const Buffer& buffer = document.buffers[view.buffer];
            files.push_back(bufferFiles[view.buffer]);
            Buffer& empty = file.buffers.emplace_back();
            empty.storage = buffer.storage;
            empty.path = buffer.path;
            empty.byteLength = buffer.byteLength;
        }

        view.buffer = place->second;
        accessor.bufferView = file.bufferViews.size();
        file.bufferViews.push_back(std::move(view));
        points.attributes.push_back({.name = attribute.name, .accessor = file.accessors.size()});
        file.accessors.push_back(std::move(accessor));
    }
}

bool PointSource::draws(const Mesh::Attribute& attribute) noexcept {
    return attribute.name == "POSITION" || attribute.name == "NORMAL" || attribute.name == "COLOR_0";
}

bool PointSource::holds(const Document& document, const Mesh::Primitive& primitive) {
    // clang-format off
    const auto isPlain = [&document](const Mesh::Attribute& attribute) {
        const Accessor& accessor = document.accessors[attribute.accessor];
        const bool stored = accessor.bufferView && !accessor.sparse && !document.bufferViews[*accessor.bufferView].compression;
        return !draws(attribute) || (stored && MeshSource::isInFile(document, *accessor.bufferView));
    };
    // clang-format on
    return primitive.octree && std::ranges::all_of(primitive.attributes, isPlain);
}

Document PointSource::read(std::uint64_t first, std::uint64_t count) const {
    Document document = file;
    for (Accessor& accessor : document.accessors) {
        const std::uint64_t stride = document.bufferViews[*accessor.bufferView].byteStride.value_or(static_cast<std::uint32_t>(accessor.getElementSize()));
        accessor.byteOffset += first * stride;
        accessor.count = count;
    }

    const std::vector<std::vector<BufferTrimmer::Range>> ranges = BufferTrimmer::trim(document);
    for (std::size_t buffer = 0; buffer < document.buffers.size(); ++buffer) {
        MeshSource::readRanges(files[buffer], ranges[buffer], document.buffers[buffer]);
    }

    return document;
}

bool PointSource::isWaiting(std::uint64_t offset) const noexcept {
    return std::ranges::any_of(files, [offset](const MeshSource::File& entry) { return entry.reader && offset < entry.reader->getSize() && entry.reader->isWaiting(offset); });
}

} // namespace haylen::gltf
