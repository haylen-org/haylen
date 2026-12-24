#include "3d/gltf/AccessorView.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <string>

namespace haylen::gltf {

AccessorView::AccessorView(const Document& document, std::size_t accessorIndex) : file(&document.file), index(accessorIndex), accessor(&document.accessors.at(accessorIndex)), components(accessor->getComponentCount()), elementSize(accessor->getElementSize()) {
    const std::size_t componentSize = Accessor::getComponentSize(accessor->componentType);
    const std::size_t rows = Accessor::getColumnRows(accessor->type);
    const std::size_t columnSize = components == rows ? componentSize * rows : (componentSize * rows + 3) / 4 * 4;
    for (std::size_t component = 0; component < components; ++component) {
        componentOffsets[component] = component / rows * columnSize + component % rows * componentSize;
    }

    if (accessor->bufferView) {
        if (*accessor->bufferView >= document.bufferViews.size()) {
            fail(ReadError::Problem::InvalidIndex, std::format("names buffer view {}, which the file lacks", *accessor->bufferView));
        }

        const BufferView& view = document.bufferViews[*accessor->bufferView];
        stride = view.byteStride.value_or(static_cast<std::uint32_t>(elementSize));
        base = locateView(document, *accessor->bufferView, accessor->byteOffset, accessor->count, stride, elementSize);
    }

    if (accessor->sparse) {
        const Accessor::Sparse& sparse = *accessor->sparse;
        sparseCount = sparse.count;
        sparseIndexSize = Accessor::getComponentSize(sparse.indicesComponentType);
        if (sparseCount > accessor->count) {
            fail(ReadError::Problem::InvalidSparseIndices, std::format("has a sparse part that replaces {} elements of its {}", sparseCount, accessor->count));
        }

        if (sparse.indicesComponentType == Accessor::ComponentType::Float || sparse.indicesComponentType == Accessor::ComponentType::Double) {
            fail(ReadError::Problem::AccessorFormat, "has sparse indices that are not integers");
        }

        sparseIndices = locateView(document, sparse.indicesBufferView, sparse.indicesByteOffset, sparseCount, sparseIndexSize, sparseIndexSize);
        sparseValues = locateView(document, sparse.valuesBufferView, sparse.valuesByteOffset, sparseCount, elementSize, elementSize);
    }
}

bool AccessorView::fits(std::uint64_t offset, std::uint64_t count, std::uint64_t stride, std::uint64_t size, std::uint64_t length) noexcept {
    if (count == 0) {
        return offset <= length;
    }

    constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();
    if (stride != 0 && count - 1 > (kMax - size) / stride) {
        return false;
    }

    const std::uint64_t span = (count - 1) * stride + size;
    return offset <= length && span <= length - offset;
}

const std::uint8_t* AccessorView::locateView(const Document& document, std::size_t view, std::uint64_t offset, std::uint64_t count, std::uint64_t step, std::uint64_t size) const {
    if (view >= document.bufferViews.size()) {
        fail(ReadError::Problem::InvalidIndex, std::format("names buffer view {}, which the file lacks", view));
    }

    const BufferView& bufferView = document.bufferViews[view];
    if (bufferView.buffer >= document.buffers.size()) {
        fail(ReadError::Problem::InvalidIndex, std::format("reads buffer view {}, which names buffer {}, which the file lacks", view, bufferView.buffer));
    }

    const Buffer& buffer = document.buffers[bufferView.buffer];
    if (!fits(bufferView.byteOffset, 1, 0, bufferView.byteLength, buffer.data.size())) {
        fail(ReadError::Problem::BufferViewOutOfRange, std::format("reads buffer view {}, which lies outside the bytes of its buffer", view));
    }

    if (!fits(offset, count, step, size, bufferView.byteLength)) {
        fail(ReadError::Problem::AccessorOutOfRange, std::format("reads outside the bytes of buffer view {}", view));
    }

    return buffer.data.data() + bufferView.byteOffset + offset;
}

std::uint64_t AccessorView::getSparseIndex(std::uint64_t position) const noexcept {
    const std::uint8_t* entry = sparseIndices + position * sparseIndexSize;
    switch (sparseIndexSize) {
    case 1:
        return *entry;
    case 2: {
        std::uint16_t value = 0;
        std::memcpy(&value, entry, sizeof(value));
        return value;
    }
    default: {
        std::uint32_t value = 0;
        std::memcpy(&value, entry, sizeof(value));
        return value;
    }
    }
}

std::uint64_t AccessorView::findSparse(std::uint64_t element) const noexcept {
    std::uint64_t first = 0;
    std::uint64_t last = sparseCount;
    while (element > 0 && first < last) {
        const std::uint64_t middle = first + (last - first) / 2;
        if (getSparseIndex(middle) < element) {
            first = middle + 1;
        } else {
            last = middle;
        }
    }

    return first;
}

void AccessorView::fail(ReadError::Problem problem, std::string_view reason) const {
    throw ReadError(problem, std::format("The accessor {} of the glTF file \"{}\" {}. Export the model again from the tool that made it, so it follows glTF 2.0.", index, *file, reason));
}

double AccessorView::normalize(Accessor::ComponentType componentType, double stored) noexcept {
    switch (componentType) {
    case Accessor::ComponentType::Byte:
        return std::max(stored / 127.0, -1.0);
    case Accessor::ComponentType::UnsignedByte:
        return stored / 255.0;
    case Accessor::ComponentType::Short:
        return std::max(stored / 32767.0, -1.0);
    case Accessor::ComponentType::UnsignedShort:
        return stored / 65535.0;
    case Accessor::ComponentType::UnsignedInt:
    case Accessor::ComponentType::Float:
    case Accessor::ComponentType::Double:
        return stored;
    }
    return stored;
}

} // namespace haylen::gltf
