#include "3d/graphics/ModelAccessors3D.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "3d/gltf/Quantizer.hpp"
#include "haylen/3d/gltf/Buffer.hpp"

namespace haylen::graphics3d {

ModelAccessors3D::ModelAccessors3D(gltf::Document& target, const ModelExport3D& options) : document(target), quantize(options.quantize), compress(options.compress == ModelExport3D::Compression::Meshopt) {
    document.buffers.emplace_back().storage = gltf::Buffer::Storage::Glb;
    if (compress) {
        document.buffers.emplace_back().storage = gltf::Buffer::Storage::Decoded;
    }
}

gltf::Accessor ModelAccessors3D::makeAccessor(gltf::Accessor::ComponentType componentType, gltf::Accessor::Type type, std::size_t count) {
    gltf::Accessor accessor;
    accessor.componentType = componentType;
    accessor.type = type;
    accessor.count = count;
    return accessor;
}

std::size_t ModelAccessors3D::addFloats(std::span<const float> values, gltf::Accessor::Type type, Use use, bool bounds) {
    const std::size_t components = gltf::Accessor::getComponentCount(type);
    const std::size_t count = values.size() / components;
    if (quantize && use == Use::Directions) {
        requireExtension(gltf::Quantizer::kExtension);
        const std::vector<std::int8_t> bytes = gltf::Quantizer::toSignedBytes(values);
        return addNormalized(gltf::Accessor::ComponentType::Byte, type, count, std::as_bytes(std::span(bytes)));
    }

    if (quantize && use == Use::Fractions && gltf::Quantizer::isUnitRange(values)) {
        const std::vector<std::uint16_t> shorts = gltf::Quantizer::toShorts(values);
        return addNormalized(gltf::Accessor::ComponentType::UnsignedShort, type, count, std::as_bytes(std::span(shorts)));
    }

    gltf::Accessor accessor = makeAccessor(gltf::Accessor::ComponentType::Float, type, count);
    if (bounds && !values.empty()) {
        const std::span<const float> first = values.first(components);
        accessor.min.assign(first.begin(), first.end());
        accessor.max = accessor.min;
        for (std::size_t index = components; index < values.size(); ++index) {
            const auto value = static_cast<double>(values[index]);
            double& least = accessor.min[index % components];
            double& greatest = accessor.max[index % components];
            least = std::min(least, value);
            greatest = std::max(greatest, value);
        }
    }

    const std::optional<gltf::BufferView::Target> target = use == Use::Values ? std::nullopt : std::optional(gltf::BufferView::Target::ArrayBuffer);
    return addAccessor(std::move(accessor), std::as_bytes(values), target);
}

// Joints take bytes when every joint of an export that quantizes fits in one, as glTF allows.
std::size_t ModelAccessors3D::addJoints(std::span<const std::uint16_t> values) {
    if (const std::optional<std::vector<std::uint8_t>> bytes = quantize ? gltf::Quantizer::toJointBytes(values) : std::nullopt) {
        return addAccessor(makeAccessor(gltf::Accessor::ComponentType::UnsignedByte, gltf::Accessor::Type::Vec4, values.size() / 4), std::as_bytes(std::span(*bytes)), gltf::BufferView::Target::ArrayBuffer);
    }

    return addAccessor(makeAccessor(gltf::Accessor::ComponentType::UnsignedShort, gltf::Accessor::Type::Vec4, values.size() / 4), std::as_bytes(values), gltf::BufferView::Target::ArrayBuffer);
}

std::size_t ModelAccessors3D::addWeights(std::span<const std::uint8_t> values) {
    return addNormalized(gltf::Accessor::ComponentType::UnsignedByte, gltf::Accessor::Type::Vec4, values.size() / 4, std::as_bytes(values));
}

std::size_t ModelAccessors3D::addFlags(std::span<const std::uint8_t> values) {
    return addAccessor(makeAccessor(gltf::Accessor::ComponentType::UnsignedByte, gltf::Accessor::Type::Scalar, values.size()), std::as_bytes(values), std::nullopt);
}

std::size_t ModelAccessors3D::addIndices(std::span<const std::uint32_t> values, std::size_t vertexCount) {
    if (vertexCount > kMaxShortVertices) {
        return addAccessor(makeAccessor(gltf::Accessor::ComponentType::UnsignedInt, gltf::Accessor::Type::Scalar, values.size()), std::as_bytes(values), gltf::BufferView::Target::ElementArrayBuffer);
    }

    std::vector<std::uint16_t> shorts;
    shorts.reserve(values.size());
    for (const std::uint32_t value : values) {
        shorts.push_back(static_cast<std::uint16_t>(value));
    }

    return addAccessor(makeAccessor(gltf::Accessor::ComponentType::UnsignedShort, gltf::Accessor::Type::Scalar, values.size()), std::as_bytes(std::span(shorts)), gltf::BufferView::Target::ElementArrayBuffer);
}

std::size_t ModelAccessors3D::addBytes(std::span<const std::byte> bytes) {
    addView(bytes);
    return document.bufferViews.size() - 1;
}

std::size_t ModelAccessors3D::addNormalized(gltf::Accessor::ComponentType componentType, gltf::Accessor::Type type, std::size_t count, std::span<const std::byte> bytes) {
    gltf::Accessor accessor = makeAccessor(componentType, type, count);
    accessor.normalized = true;
    return addAccessor(std::move(accessor), bytes, gltf::BufferView::Target::ArrayBuffer);
}

// Every element of a vertex starts on four bytes, as glTF asks, so a view whose elements are smaller names the stride between them.
std::size_t ModelAccessors3D::addAccessor(gltf::Accessor accessor, std::span<const std::byte> bytes, std::optional<gltf::BufferView::Target> target) {
    const std::size_t size = gltf::Accessor::getComponentSize(accessor.componentType) * gltf::Accessor::getComponentCount(accessor.type);
    const bool pads = target == gltf::BufferView::Target::ArrayBuffer && size % 4 != 0;
    const std::size_t stride = pads ? (size + 3) / 4 * 4 : size;
    std::vector<std::byte> padded;
    if (pads) {
        padded.resize(accessor.count * stride);
        for (std::size_t element = 0; element < accessor.count; ++element) {
            std::ranges::copy(bytes.subspan(element * size, size), padded.begin() + static_cast<std::ptrdiff_t>(element * stride));
        }
    }

    const std::span<const std::byte> elements = pads ? std::span<const std::byte>(padded) : bytes;
    const gltf::MeshoptEncoder::Mode mode = target == gltf::BufferView::Target::ElementArrayBuffer ? gltf::MeshoptEncoder::Mode::Triangles : gltf::MeshoptEncoder::Mode::Attributes;
    const auto step = static_cast<std::uint32_t>(stride);
    gltf::BufferView& view = compress && gltf::MeshoptEncoder::accepts(mode, accessor.count, step) ? addStream(elements, mode, step) : addView(elements);
    view.target = target;
    if (pads) {
        view.byteStride = step;
    }

    accessor.bufferView = document.bufferViews.size() - 1;
    document.accessors.push_back(std::move(accessor));
    return document.accessors.size() - 1;
}

gltf::BufferView& ModelAccessors3D::addView(std::span<const std::byte> bytes) {
    const std::uint64_t offset = append(kFile, {reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
    gltf::BufferView& view = document.bufferViews.emplace_back();
    view.buffer = kFile;
    view.byteOffset = offset;
    view.byteLength = bytes.size();
    return view;
}

gltf::BufferView& ModelAccessors3D::addStream(std::span<const std::byte> bytes, gltf::MeshoptEncoder::Mode mode, std::uint32_t stride) {
    const std::span<const std::uint8_t> plain(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    const std::vector<std::uint8_t> stream = gltf::MeshoptEncoder::encode(mode, plain, stride);
    gltf::BufferView::Compression compression;
    compression.extension = gltf::MeshoptEncoder::kExtension;
    compression.buffer = kFile;
    compression.byteOffset = append(kFile, stream);
    compression.byteLength = stream.size();
    compression.byteStride = stride;
    compression.count = plain.size() / stride;
    compression.mode = mode;

    const std::uint64_t offset = append(kPlain, plain);
    gltf::BufferView& view = document.bufferViews.emplace_back();
    view.buffer = kPlain;
    view.byteOffset = offset;
    view.byteLength = plain.size();
    view.compression = std::move(compression);
    return view;
}

std::uint64_t ModelAccessors3D::append(std::size_t buffer, std::span<const std::uint8_t> bytes) {
    gltf::Buffer& target = document.buffers[buffer];
    target.data.resize((target.data.size() + 3) / 4 * 4);
    const std::uint64_t offset = target.data.size();
    target.data.insert(target.data.end(), bytes.begin(), bytes.end());
    target.byteLength = target.data.size();
    return offset;
}

void ModelAccessors3D::requireExtension(std::string_view name) {
    for (std::vector<std::string>* list : {&document.extensionsUsed, &document.extensionsRequired}) {
        if (std::ranges::find(*list, name) == list->end()) {
            list->emplace_back(name);
        }
    }
}

} // namespace haylen::graphics3d
