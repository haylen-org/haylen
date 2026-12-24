#include "3d/gltf/BufferPacker3D.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "3d/gltf/FormatNames3D.hpp"

namespace haylen::gltf {

BufferPacker3D::BufferPacker3D(const GltfDocument3D& source) : document(source), places(source.buffers.size()) {
    checkRanges();

    // Decoded bytes move only when something reads them without the compressed data that they came from.
    const std::set<std::size_t> read = collectReadViews();
    std::set<std::size_t> moved;
    for (std::size_t view = 0; view < document.bufferViews.size(); ++view) {
        if (!document.bufferViews[view].compression && read.contains(view)) {
            moved.insert(document.bufferViews[view].buffer);
        }
    }

    for (std::size_t buffer = 0; buffer < document.buffers.size(); ++buffer) {
        if (!isDecoded(buffer) || moved.contains(buffer)) {
            places[buffer].offset = append(document.buffers[buffer].data);
        }
    }

    for (const GltfBufferView3D& view : document.bufferViews) {
        Place& place = places[view.buffer];
        const bool dropped = !view.compression && !place.offset;
        views.push_back(dropped ? std::optional<std::size_t>() : viewCount++);
        if (dropped || place.offset) {
            continue;
        }

        // The binary chunk is the first buffer of the file, so the fallback buffers follow it.
        required.insert(view.compression->extension);
        if (!place.fallback) {
            fallbacks.push_back({.buffer = view.buffer, .extension = view.compression->extension});
            place.fallback = fallbacks.size();
        }
    }
}

std::optional<std::size_t> BufferPacker3D::findView(std::size_t view) const {
    if (view >= views.size()) {
        throw std::invalid_argument("The model \"" + document.file + "\" names the buffer view " + std::to_string(view) + ", while it holds " + std::to_string(views.size()) + ".");
    }

    return views[view];
}

std::size_t BufferPacker3D::add(std::span<const std::uint8_t> data) {
    added.push_back({.offset = append(data), .length = data.size()});
    return viewCount + added.size() - 1;
}

core::Json BufferPacker3D::writeViews(ObjectWriter3D& objects) const {
    core::Json list = core::Json::array();
    for (std::size_t index = 0; index < document.bufferViews.size(); ++index) {
        if (!views[index]) {
            continue;
        }

        const GltfBufferView3D& view = document.bufferViews[index];
        const Place& place = places[view.buffer];
        core::Json object{{"buffer", place.fallback.value_or(0)}, {"byteLength", view.byteLength}};
        ObjectWriter3D::setName(object, view.name);
        ObjectWriter3D::set(object, "byteOffset", place.offset.value_or(0) + view.byteOffset, 0);
        if (view.byteStride) {
            object["byteStride"] = *view.byteStride;
        }

        if (view.target) {
            object["target"] = FormatNames3D::getTargetCode(*view.target);
        }

        core::Json extensions = ObjectWriter3D::copyExtensions(view.extensions);
        if (view.compression) {
            writeCompression(extensions, *view.compression);
        }

        objects.finish(object, std::move(extensions), view.extras);
        list.push_back(std::move(object));
    }

    for (const Range& range : added) {
        core::Json object{{"buffer", 0}, {"byteLength", range.length}};
        ObjectWriter3D::set(object, "byteOffset", range.offset, 0);
        list.push_back(std::move(object));
    }

    return list;
}

core::Json BufferPacker3D::writeBuffers(ObjectWriter3D& objects) const {
    core::Json list = core::Json::array();
    if (bytes.empty()) {
        return list;
    }

    core::Json chunk{{"byteLength", bytes.size()}};
    const auto first = std::ranges::find_if(document.buffers, [](const GltfBuffer3D& buffer) { return buffer.storage != GltfBuffer3D::Storage::Decoded; });
    if (first != document.buffers.end()) {
        ObjectWriter3D::setName(chunk, first->name);
        objects.finish(chunk, ObjectWriter3D::copyExtensions(first->extensions), first->extras);
    }

    list.push_back(std::move(chunk));
    for (const Fallback& fallback : fallbacks) {
        const GltfBuffer3D& buffer = document.buffers[fallback.buffer];
        core::Json object{{"byteLength", buffer.byteLength}};
        ObjectWriter3D::setName(object, buffer.name);
        core::Json extensions = ObjectWriter3D::copyExtensions(buffer.extensions);
        (*ObjectWriter3D::open(extensions, fallback.extension, true))["fallback"] = true;
        objects.finish(object, std::move(extensions), buffer.extras);
        list.push_back(std::move(object));
    }

    return list;
}

void BufferPacker3D::writeCompression(core::Json& extensions, const GltfBufferView3D::Compression& compression) const {
    core::Json& stream = *ObjectWriter3D::open(extensions, compression.extension, true);
    stream["buffer"] = 0;
    ObjectWriter3D::set(stream, "byteOffset", places[compression.buffer].offset.value_or(0) + compression.byteOffset, 0);
    stream["byteLength"] = compression.byteLength;
    stream["byteStride"] = compression.byteStride;
    stream["count"] = compression.count;
    stream["mode"] = FormatNames3D::CompressionModes::name(compression.mode);
    ObjectWriter3D::set(stream, "filter", FormatNames3D::CompressionFilters::name(compression.filter), FormatNames3D::CompressionFilters::name(GltfBufferView3D::Compression::Filter::None));
}

void BufferPacker3D::checkRanges() const {
    for (std::size_t index = 0; index < document.bufferViews.size(); ++index) {
        const GltfBufferView3D& view = document.bufferViews[index];
        checkRange(index, view.buffer, view.byteOffset, view.byteLength);
        if (view.compression) {
            checkRange(index, view.compression->buffer, view.compression->byteOffset, view.compression->byteLength);
        }
    }
}

void BufferPacker3D::checkRange(std::size_t view, std::size_t buffer, std::uint64_t offset, std::uint64_t length) const {
    const std::uint64_t held = buffer < document.buffers.size() ? document.buffers[buffer].data.size() : 0;
    if (offset > held || length > held - offset) {
        throw std::invalid_argument("The buffer view " + std::to_string(view) + " of the model \"" + document.file + "\" reaches past the bytes of its buffer.");
    }
}

std::set<std::size_t> BufferPacker3D::collectReadViews() const {
    std::set<std::size_t> filled;
    std::set<std::size_t> read;
    for (const GltfMesh3D& mesh : document.meshes) {
        for (const GltfMesh3D::Primitive& primitive : mesh.primitives) {
            if (primitive.gaussianSplatting && primitive.gaussianSplatting->spzBufferView) {
                read.insert(*primitive.gaussianSplatting->spzBufferView);
            }

            if (primitive.octree) {
                read.insert(primitive.octree->bufferView);
            }

            if (!primitive.draco) {
                continue;
            }

            read.insert(primitive.draco->bufferView);
            for (const GltfMesh3D::Primitive::Draco::Attribute& attribute : primitive.draco->attributes) {
                if (const std::optional<std::size_t> accessor = primitive.findAttribute(attribute.name)) {
                    filled.insert(*accessor);
                }
            }

            if (primitive.indices) {
                filled.insert(*primitive.indices);
            }
        }
    }

    for (std::size_t index = 0; index < document.accessors.size(); ++index) {
        const GltfAccessor3D& accessor = document.accessors[index];
        if (accessor.bufferView && !filled.contains(index)) {
            read.insert(*accessor.bufferView);
        }

        if (accessor.sparse) {
            read.insert({accessor.sparse->indicesBufferView, accessor.sparse->valuesBufferView});
        }
    }

    for (const GltfImage3D& image : document.images) {
        if (image.bufferView) {
            read.insert(*image.bufferView);
        }
    }

    for (const GltfVideo3D& video : document.videos) {
        if (video.bufferView) {
            read.insert(*video.bufferView);
        }
    }

    for (const GltfAudioClip3D& clip : document.audioClips) {
        if (clip.bufferView) {
            read.insert(*clip.bufferView);
        }
    }

    for (const GltfLightProfile3D& profile : document.lightProfiles) {
        if (profile.bufferView) {
            read.insert(*profile.bufferView);
        }
    }

    return read;
}

bool BufferPacker3D::isDecoded(std::size_t buffer) const {
    return document.buffers[buffer].storage == GltfBuffer3D::Storage::Decoded;
}

std::uint64_t BufferPacker3D::append(std::span<const std::uint8_t> data) {
    bytes.resize((bytes.size() + kAlignment - 1) / kAlignment * kAlignment);
    const std::uint64_t offset = bytes.size();
    bytes.insert(bytes.end(), data.begin(), data.end());
    return offset;
}

} // namespace haylen::gltf
