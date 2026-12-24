#include "3d/gltf/AccessorView3D.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <string>

namespace haylen::gltf {

AccessorView3D::AccessorView3D(const GltfDocument3D& document, std::size_t accessorIndex) : file(&document.file), index(accessorIndex), accessor(&document.accessors.at(accessorIndex)), components(accessor->getComponentCount()), elementSize(accessor->getElementSize()) {
    const std::size_t componentSize = GltfAccessor3D::getComponentSize(accessor->componentType);
    const std::size_t rows = GltfAccessor3D::getColumnRows(accessor->type);
    const std::size_t columnSize = components == rows ? componentSize * rows : (componentSize * rows + 3) / 4 * 4;
    for (std::size_t component = 0; component < components; ++component) {
        componentOffsets[component] = component / rows * columnSize + component % rows * componentSize;
    }

    if (accessor->bufferView) {
        if (*accessor->bufferView >= document.bufferViews.size()) {
            fail(GltfReadError3D::Problem::InvalidIndex, std::format("names buffer view {}, which the file lacks", *accessor->bufferView));
        }

        const GltfBufferView3D& view = document.bufferViews[*accessor->bufferView];
        stride = view.byteStride.value_or(static_cast<std::uint32_t>(elementSize));
        base = locateView(document, *accessor->bufferView, accessor->byteOffset, accessor->count, stride, elementSize);
    }

    if (accessor->sparse) {
        const GltfAccessor3D::Sparse& sparse = *accessor->sparse;
        sparseCount = sparse.count;
        sparseIndexSize = GltfAccessor3D::getComponentSize(sparse.indicesComponentType);
        if (sparseCount > accessor->count) {
            fail(GltfReadError3D::Problem::InvalidSparseIndices, std::format("has a sparse part that replaces {} elements of its {}", sparseCount, accessor->count));
        }

        if (sparse.indicesComponentType == GltfAccessor3D::ComponentType::Float || sparse.indicesComponentType == GltfAccessor3D::ComponentType::Double) {
            fail(GltfReadError3D::Problem::AccessorFormat, "has sparse indices that are not integers");
        }

        sparseIndices = locateView(document, sparse.indicesBufferView, sparse.indicesByteOffset, sparseCount, sparseIndexSize, sparseIndexSize);
        sparseValues = locateView(document, sparse.valuesBufferView, sparse.valuesByteOffset, sparseCount, elementSize, elementSize);
    }
}

bool AccessorView3D::fits(std::uint64_t offset, std::uint64_t count, std::uint64_t stride, std::uint64_t size, std::uint64_t length) noexcept {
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

const std::uint8_t* AccessorView3D::locateView(const GltfDocument3D& document, std::size_t view, std::uint64_t offset, std::uint64_t count, std::uint64_t step, std::uint64_t size) const {
    if (view >= document.bufferViews.size()) {
        fail(GltfReadError3D::Problem::InvalidIndex, std::format("names buffer view {}, which the file lacks", view));
    }

    const GltfBufferView3D& bufferView = document.bufferViews[view];
    if (bufferView.buffer >= document.buffers.size()) {
        fail(GltfReadError3D::Problem::InvalidIndex, std::format("reads buffer view {}, which names buffer {}, which the file lacks", view, bufferView.buffer));
    }

    const GltfBuffer3D& buffer = document.buffers[bufferView.buffer];
    if (!fits(bufferView.byteOffset, 1, 0, bufferView.byteLength, buffer.data.size())) {
        fail(GltfReadError3D::Problem::BufferViewOutOfRange, std::format("reads buffer view {}, which lies outside the bytes of its buffer", view));
    }

    if (!fits(offset, count, step, size, bufferView.byteLength)) {
        fail(GltfReadError3D::Problem::AccessorOutOfRange, std::format("reads outside the bytes of buffer view {}", view));
    }

    return buffer.data.data() + bufferView.byteOffset + offset;
}

std::uint64_t AccessorView3D::getSparseIndex(std::uint64_t position) const noexcept {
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

std::uint64_t AccessorView3D::findSparse(std::uint64_t element) const noexcept {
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

void AccessorView3D::fail(GltfReadError3D::Problem problem, std::string_view reason) const {
    throw GltfReadError3D(problem, std::format("The accessor {} of the glTF file \"{}\" {}. Export the model again from the tool that made it, so it follows glTF 2.0.", index, *file, reason));
}

double AccessorView3D::normalize(GltfAccessor3D::ComponentType componentType, double stored) noexcept {
    switch (componentType) {
    case GltfAccessor3D::ComponentType::Byte:
        return std::max(stored / 127.0, -1.0);
    case GltfAccessor3D::ComponentType::UnsignedByte:
        return stored / 255.0;
    case GltfAccessor3D::ComponentType::Short:
        return std::max(stored / 32767.0, -1.0);
    case GltfAccessor3D::ComponentType::UnsignedShort:
        return stored / 65535.0;
    case GltfAccessor3D::ComponentType::UnsignedInt:
    case GltfAccessor3D::ComponentType::Float:
    case GltfAccessor3D::ComponentType::Double:
        return stored;
    }
    return stored;
}

} // namespace haylen::gltf
