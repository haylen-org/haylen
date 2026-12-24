#include "3d/gltf/BufferTrimmer.hpp"

#include <algorithm>
#include <utility>

namespace haylen::gltf {

std::vector<std::vector<BufferTrimmer::Range>> BufferTrimmer::trim(Document& document) {
    BufferTrimmer trimmer(document);
    trimmer.collect();
    trimmer.narrow();
    trimmer.group();
    std::vector<std::vector<Range>> ranges(document.buffers.size());
    for (std::size_t buffer = 0; buffer < document.buffers.size(); ++buffer) {
        if (document.buffers[buffer].storage == Buffer::Storage::DataUri) {
            continue;
        }

        std::vector<Range> held = trimmer.layOut(buffer);
        trimmer.move(buffer, held);
        if (document.buffers[buffer].storage != Buffer::Storage::Decoded) {
            ranges[buffer] = std::move(held);
        }
    }

    return ranges;
}

void BufferTrimmer::collect() {
    for (const Accessor& accessor : document.accessors) {
        readElements(accessor);
        if (accessor.sparse) {
            readWhole(accessor.sparse->indicesBufferView);
            readWhole(accessor.sparse->valuesBufferView);
        }
    }

    for (const Mesh& mesh : document.meshes) {
        for (const Mesh::Primitive& primitive : mesh.primitives) {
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

    for (const Image& image : document.images) {
        if (image.bufferView && !image.place) {
            readWhole(*image.bufferView);
        }
    }

    for (const Video& video : document.videos) {
        if (video.bufferView) {
            readWhole(*video.bufferView);
        }
    }

    for (const LightProfile& profile : document.lightProfiles) {
        if (profile.bufferView) {
            readWhole(*profile.bufferView);
        }
    }

    for (const AudioClip& clip : document.audioClips) {
        if (clip.bufferView) {
            readWhole(*clip.bufferView);
        }
    }
}

void BufferTrimmer::readWhole(std::size_t view) {
    uses[view].read = true;
    uses[view].whole = true;
}

void BufferTrimmer::readElements(const Accessor& accessor) {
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
void BufferTrimmer::narrow() {
    std::vector<std::uint64_t> starts(uses.size(), 0);
    for (std::size_t view = 0; view < uses.size(); ++view) {
        const Use& use = uses[view];
        BufferView& target = document.bufferViews[view];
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

    for (Accessor& accessor : document.accessors) {
        if (accessor.bufferView) {
            accessor.byteOffset -= starts[*accessor.bufferView];
        }
    }
}

// The range of a compressed stream is checked only once it decodes, so one past the end of its buffer stays where it is, for the decoder to refuse.
bool BufferTrimmer::holdsStream(const BufferView& view, std::size_t buffer, std::uint64_t length) noexcept {
    const std::optional<BufferView::Compression>& stream = view.compression;
    return stream && stream->buffer == buffer && stream->byteOffset <= length && stream->byteLength <= length - stream->byteOffset;
}

void BufferTrimmer::group() {
    viewsOfBuffer.resize(document.buffers.size());
    for (std::size_t index = 0; index < document.bufferViews.size(); ++index) {
        const BufferView& view = document.bufferViews[index];
        viewsOfBuffer[view.buffer].push_back(index);
        if (view.compression && view.compression->buffer != view.buffer) {
            viewsOfBuffer[view.compression->buffer].push_back(index);
        }
    }
}

std::vector<BufferTrimmer::Range> BufferTrimmer::layOut(std::size_t buffer) const {
    std::vector<Range> held;
    // clang-format off
    const auto add = [&held](std::uint64_t offset, std::uint64_t length) {
        const std::uint64_t first = offset / kAlignment * kAlignment;
        held.push_back({.source = first, .length = offset - first + length});
    };
    // clang-format on
    for (const std::size_t index : viewsOfBuffer[buffer]) {
        const BufferView& view = document.bufferViews[index];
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

void BufferTrimmer::move(std::size_t buffer, const std::vector<Range>& ranges) {
    const std::uint64_t length = std::exchange(document.buffers[buffer].byteLength, ranges.empty() ? 0 : ranges.back().target + ranges.back().length);
    for (const std::size_t index : viewsOfBuffer[buffer]) {
        BufferView& view = document.bufferViews[index];
        if (view.buffer == buffer && view.byteLength > 0) {
            view.byteOffset = place(ranges, view.byteOffset);
        }

        if (holdsStream(view, buffer, length)) {
            view.compression->byteOffset = place(ranges, view.compression->byteOffset);
        }
    }
}

std::uint64_t BufferTrimmer::place(const std::vector<Range>& ranges, std::uint64_t offset) {
    const auto after = std::ranges::upper_bound(ranges, offset, {}, &Range::source);
    const Range& range = *std::prev(after);
    return range.target + (offset - range.source);
}

} // namespace haylen::gltf
