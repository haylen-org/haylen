#include "3d/gltf/BufferTrimmer3D.hpp"

#include <algorithm>
#include <utility>

namespace haylen::gltf {

std::vector<std::vector<BufferTrimmer3D::Range>> BufferTrimmer3D::trim(GltfDocument3D& document) {
    BufferTrimmer3D trimmer(document);
    trimmer.collect();
    trimmer.narrow();
    trimmer.group();
    std::vector<std::vector<Range>> ranges(document.buffers.size());
    for (std::size_t buffer = 0; buffer < document.buffers.size(); ++buffer) {
        if (document.buffers[buffer].storage == GltfBuffer3D::Storage::DataUri) {
            continue;
        }

        std::vector<Range> held = trimmer.layOut(buffer);
        trimmer.move(buffer, held);
        if (document.buffers[buffer].storage != GltfBuffer3D::Storage::Decoded) {
            ranges[buffer] = std::move(held);
        }
    }

    return ranges;
}

void BufferTrimmer3D::collect() {
    for (const GltfAccessor3D& accessor : document.accessors) {
        readElements(accessor);
        if (accessor.sparse) {
            readWhole(accessor.sparse->indicesBufferView);
            readWhole(accessor.sparse->valuesBufferView);
        }
    }

    for (const GltfMesh3D& mesh : document.meshes) {
        for (const GltfMesh3D::Primitive& primitive : mesh.primitives) {
            if (primitive.draco) {
                readWhole(primitive.draco->bufferView);
            }

            if (primitive.gaussianSplatting && primitive.gaussianSplatting->spzBufferView) {
                readWhole(*primitive.gaussianSplatting->spzBufferView);
            }

            if (primitive.octree) {
                readWhole(primitive.octree->bufferView);
            }
        }
    }

    for (const GltfImage3D& image : document.images) {
        if (image.bufferView && !image.place) {
            readWhole(*image.bufferView);
        }
    }

    for (const GltfVideo3D& video : document.videos) {
        if (video.bufferView) {
            readWhole(*video.bufferView);
        }
    }

    for (const GltfLightProfile3D& profile : document.lightProfiles) {
        if (profile.bufferView) {
            readWhole(*profile.bufferView);
        }
    }

    for (const GltfAudioClip3D& clip : document.audioClips) {
        if (clip.bufferView) {
            readWhole(*clip.bufferView);
        }
    }
}

void BufferTrimmer3D::readWhole(std::size_t view) {
    uses[view].read = true;
    uses[view].whole = true;
}

void BufferTrimmer3D::readElements(const GltfAccessor3D& accessor) {
    if (!accessor.bufferView) {
        return;
    }

    const std::uint64_t size = accessor.getElementSize();
    const std::uint64_t stride = document.bufferViews[*accessor.bufferView].byteStride.value_or(static_cast<std::uint32_t>(size));
    const std::uint64_t end = accessor.byteOffset + (accessor.count - 1) * stride + size;
    Use& use = uses[*accessor.bufferView];
    use.first = use.read ? std::min(use.first, accessor.byteOffset) : accessor.byteOffset;
    use.end = std::max(use.end, end);
    use.read = true;
}

// The codec of a compressed view decodes all of its elements at once, so such a view stays whole while anything reads it.
void BufferTrimmer3D::narrow() {
    std::vector<std::uint64_t> starts(uses.size(), 0);
    for (std::size_t view = 0; view < uses.size(); ++view) {
        const Use& use = uses[view];
        GltfBufferView3D& target = document.bufferViews[view];
        if (!use.read) {
            target.compression.reset();
            target.byteOffset = 0;
            target.byteLength = 0;
        } else if (!use.whole && !target.compression) {
            starts[view] = use.first / kAlignment * kAlignment;
            target.byteOffset += starts[view];
            target.byteLength = use.end - starts[view];
        }
    }

    for (GltfAccessor3D& accessor : document.accessors) {
        if (accessor.bufferView) {
            accessor.byteOffset -= starts[*accessor.bufferView];
        }
    }
}

// The range of a compressed stream is checked only once it decodes, so one past the end of its buffer stays where it is, for the decoder to refuse.
bool BufferTrimmer3D::holdsStream(const GltfBufferView3D& view, std::size_t buffer, std::uint64_t length) noexcept {
    const std::optional<GltfBufferView3D::Compression>& stream = view.compression;
    return stream && stream->buffer == buffer && stream->byteOffset <= length && stream->byteLength <= length - stream->byteOffset;
}

void BufferTrimmer3D::group() {
    viewsOfBuffer.resize(document.buffers.size());
    for (std::size_t index = 0; index < document.bufferViews.size(); ++index) {
        const GltfBufferView3D& view = document.bufferViews[index];
        viewsOfBuffer[view.buffer].push_back(index);
        if (view.compression && view.compression->buffer != view.buffer) {
            viewsOfBuffer[view.compression->buffer].push_back(index);
        }
    }
}

std::vector<BufferTrimmer3D::Range> BufferTrimmer3D::layOut(std::size_t buffer) const {
    std::vector<Range> held;
    // clang-format off
    const auto add = [&held](std::uint64_t offset, std::uint64_t length) {
        const std::uint64_t first = offset / kAlignment * kAlignment;
        held.push_back({.source = first, .length = offset - first + length});
    };
    // clang-format on
    for (const std::size_t index : viewsOfBuffer[buffer]) {
        const GltfBufferView3D& view = document.bufferViews[index];
        if (view.buffer == buffer && view.byteLength > 0) {
            add(view.byteOffset, view.byteLength);
        }

        if (holdsStream(view, buffer, document.buffers[buffer].byteLength)) {
            add(view.compression->byteOffset, view.compression->byteLength);
        }
    }

    std::ranges::sort(held, {}, &Range::source);
    std::vector<Range> joined;
    for (const Range& range : held) {
        if (!joined.empty() && range.source <= joined.back().source + joined.back().length + kGap) {
            Range& last = joined.back();
            last.length = std::max(last.length, range.source + range.length - last.source);
        } else {
            joined.push_back(range);
        }
    }

    std::uint64_t target = 0;
    for (Range& range : joined) {
        range.target = target;
        target += (range.length + kAlignment - 1) / kAlignment * kAlignment;
    }

    return joined;
}

void BufferTrimmer3D::move(std::size_t buffer, const std::vector<Range>& ranges) {
    const std::uint64_t length = std::exchange(document.buffers[buffer].byteLength, ranges.empty() ? 0 : ranges.back().target + ranges.back().length);
    for (const std::size_t index : viewsOfBuffer[buffer]) {
        GltfBufferView3D& view = document.bufferViews[index];
        if (view.buffer == buffer && view.byteLength > 0) {
            view.byteOffset = place(ranges, view.byteOffset);
        }

        if (holdsStream(view, buffer, length)) {
            view.compression->byteOffset = place(ranges, view.compression->byteOffset);
        }
    }
}

std::uint64_t BufferTrimmer3D::place(const std::vector<Range>& ranges, std::uint64_t offset) {
    const auto after = std::ranges::upper_bound(ranges, offset, {}, &Range::source);
    const Range& range = *std::prev(after);
    return range.target + (offset - range.source);
}

} // namespace haylen::gltf
