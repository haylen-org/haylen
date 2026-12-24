#include "3d/graphics/ModelAccessors3D.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "3d/gltf/Quantizer3D.hpp"
#include "haylen/3d/gltf/GltfBuffer3D.hpp"

namespace haylen::graphics3d {

ModelAccessors3D::ModelAccessors3D(gltf::GltfDocument3D& target, const ModelExport3D& options, const gltf::DracoEncoder3D* encoder) : document(target), quantize(options.quantize), streams(options.compress == ModelExport3D::Compression::Meshopt), draco(encoder) {
    document.buffers.emplace_back().storage = gltf::GltfBuffer3D::Storage::Glb;
    if (streams || draco != nullptr) {
        document.buffers.emplace_back().storage = gltf::GltfBuffer3D::Storage::Decoded;
    }
}

gltf::GltfAccessor3D ModelAccessors3D::makeAccessor(gltf::GltfAccessor3D::ComponentType componentType, gltf::GltfAccessor3D::Type type, std::size_t count) {
    gltf::GltfAccessor3D accessor;
    accessor.componentType = componentType;
    accessor.type = type;
    accessor.count = count;
    return accessor;
}

std::size_t ModelAccessors3D::addFloats(std::span<const float> values, gltf::GltfAccessor3D::Type type, Use use, bool bounds) {
    const std::size_t components = gltf::GltfAccessor3D::getComponentCount(type);
    const std::size_t count = values.size() / components;
    if (quantize && use == Use::Directions) {
        requireExtension(gltf::Quantizer3D::kExtension);
        const std::vector<std::int8_t> bytes = gltf::Quantizer3D::toSignedBytes(values);
        return addNormalized(gltf::GltfAccessor3D::ComponentType::Byte, type, count, std::as_bytes(std::span(bytes)));
    }

    if (quantize && use == Use::Fractions && gltf::Quantizer3D::isUnitRange(values)) {
        const std::vector<std::uint16_t> shorts = gltf::Quantizer3D::toShorts(values);
        return addNormalized(gltf::GltfAccessor3D::ComponentType::UnsignedShort, type, count, std::as_bytes(std::span(shorts)));
    }

    gltf::GltfAccessor3D accessor = makeAccessor(gltf::GltfAccessor3D::ComponentType::Float, type, count);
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

    const Part part = use == Use::Values ? Part::Values : use == Use::Differences ? Part::Differences : Part::Vertices;
    return addAccessor(std::move(accessor), std::as_bytes(values), part);
}

// Joints take bytes when every joint of an export that quantizes fits in one, as glTF allows.
std::size_t ModelAccessors3D::addJoints(std::span<const std::uint16_t> values) {
    if (const std::optional<std::vector<std::uint8_t>> bytes = quantize ? gltf::Quantizer3D::toJointBytes(values) : std::nullopt) {
        return addAccessor(makeAccessor(gltf::GltfAccessor3D::ComponentType::UnsignedByte, gltf::GltfAccessor3D::Type::Vec4, values.size() / 4), std::as_bytes(std::span(*bytes)), Part::Vertices);
    }

    return addAccessor(makeAccessor(gltf::GltfAccessor3D::ComponentType::UnsignedShort, gltf::GltfAccessor3D::Type::Vec4, values.size() / 4), std::as_bytes(values), Part::Vertices);
}

std::size_t ModelAccessors3D::addWeights(std::span<const std::uint8_t> values) {
    return addNormalized(gltf::GltfAccessor3D::ComponentType::UnsignedByte, gltf::GltfAccessor3D::Type::Vec4, values.size() / 4, std::as_bytes(values));
}

std::size_t ModelAccessors3D::addFlags(std::span<const std::uint8_t> values) {
    return addAccessor(makeAccessor(gltf::GltfAccessor3D::ComponentType::UnsignedByte, gltf::GltfAccessor3D::Type::Scalar, values.size()), std::as_bytes(values), Part::Values);
}

std::size_t ModelAccessors3D::addIndices(std::span<const std::uint32_t> values, std::size_t vertexCount) {
    if (vertexCount > kMaxShortVertices) {
        return addAccessor(makeAccessor(gltf::GltfAccessor3D::ComponentType::UnsignedInt, gltf::GltfAccessor3D::Type::Scalar, values.size()), std::as_bytes(values), Part::Indices);
    }

    std::vector<std::uint16_t> shorts;
    shorts.reserve(values.size());
    for (const std::uint32_t value : values) {
        shorts.push_back(static_cast<std::uint16_t>(value));
    }

    return addAccessor(makeAccessor(gltf::GltfAccessor3D::ComponentType::UnsignedShort, gltf::GltfAccessor3D::Type::Scalar, values.size()), std::as_bytes(std::span(shorts)), Part::Indices);
}

std::size_t ModelAccessors3D::addBytes(std::span<const std::byte> bytes) {
    addView(bytes, kFile);
    return document.bufferViews.size() - 1;
}

std::size_t ModelAccessors3D::addNormalized(gltf::GltfAccessor3D::ComponentType componentType, gltf::GltfAccessor3D::Type type, std::size_t count, std::span<const std::byte> bytes) {
    gltf::GltfAccessor3D accessor = makeAccessor(componentType, type, count);
    accessor.normalized = true;
    return addAccessor(std::move(accessor), bytes, Part::Vertices);
}

// The data of Draco may hold the vertices in another order and a vertex more than once, so the accessors take the counts that it decodes into.
void ModelAccessors3D::compressTriangles(gltf::GltfMesh3D::Primitive& primitive) {
    if (draco == nullptr) {
        return;
    }

    const gltf::DracoEncoder3D::Encoded encoded = draco->encode(document, primitive);
    gltf::GltfMesh3D::Primitive::Draco data;
    data.bufferView = addBytes(std::as_bytes(std::span(encoded.bytes)));
    for (const gltf::GltfMesh3D::Attribute& attribute : primitive.attributes) {
        data.attributes.push_back({.name = attribute.name, .id = static_cast<std::uint32_t>(data.attributes.size())});
        document.accessors[attribute.accessor].count = encoded.vertexCount;
    }

    gltf::GltfAccessor3D& indices = document.accessors[*primitive.indices];
    indices.count = encoded.indexCount;
    indices.componentType = encoded.vertexCount > kMaxShortVertices ? gltf::GltfAccessor3D::ComponentType::UnsignedInt : gltf::GltfAccessor3D::ComponentType::UnsignedShort;
    primitive.draco = std::move(data);
}

// Every element of a vertex starts on four bytes, as glTF asks, so a view whose elements are smaller names the stride between them.
std::size_t ModelAccessors3D::addAccessor(gltf::GltfAccessor3D accessor, std::span<const std::byte> bytes, Part part) {
    const std::size_t size = gltf::GltfAccessor3D::getComponentSize(accessor.componentType) * gltf::GltfAccessor3D::getComponentCount(accessor.type);
    const bool pads = (part == Part::Vertices || part == Part::Differences) && size % 4 != 0;
    const std::size_t stride = pads ? (size + 3) / 4 * 4 : size;
    std::vector<std::byte> padded;
    if (pads) {
        padded.resize(static_cast<std::size_t>(accessor.count) * stride);
        for (std::size_t element = 0; element < accessor.count; ++element) {
            std::ranges::copy(bytes.subspan(element * size, size), padded.begin() + static_cast<std::ptrdiff_t>(element * stride));
        }
    }

    const std::span<const std::byte> elements = pads ? std::span<const std::byte>(padded) : bytes;
    const gltf::MeshoptEncoder3D::Mode mode = part == Part::Indices ? gltf::MeshoptEncoder3D::Mode::Triangles : gltf::MeshoptEncoder3D::Mode::Attributes;
    const auto step = static_cast<std::uint32_t>(stride);
    const bool plain = draco != nullptr && (part == Part::Vertices || part == Part::Indices);
    gltf::GltfBufferView3D& view = streams && gltf::MeshoptEncoder3D::accepts(mode, accessor.count, step) ? addStream(elements, mode, step) : addView(elements, plain ? kPlain : kFile);
    if (part != Part::Values) {
        view.target = part == Part::Indices ? gltf::GltfBufferView3D::Target::ElementArrayBuffer : gltf::GltfBufferView3D::Target::ArrayBuffer;
    }

    if (pads) {
        view.byteStride = step;
    }

    accessor.bufferView = document.bufferViews.size() - 1;
    document.accessors.push_back(std::move(accessor));
    return document.accessors.size() - 1;
}

gltf::GltfBufferView3D& ModelAccessors3D::addView(std::span<const std::byte> bytes, std::size_t buffer) {
    const std::uint64_t offset = append(buffer, {reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
    gltf::GltfBufferView3D& view = document.bufferViews.emplace_back();
    view.buffer = buffer;
    view.byteOffset = offset;
    view.byteLength = bytes.size();
    return view;
}

gltf::GltfBufferView3D& ModelAccessors3D::addStream(std::span<const std::byte> bytes, gltf::MeshoptEncoder3D::Mode mode, std::uint32_t stride) {
    const std::span<const std::uint8_t> plain(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    const std::vector<std::uint8_t> stream = gltf::MeshoptEncoder3D::encode(mode, plain, stride);
    gltf::GltfBufferView3D::Compression compression;
    compression.extension = gltf::MeshoptEncoder3D::kExtension;
    compression.buffer = kFile;
    compression.byteOffset = append(kFile, stream);
    compression.byteLength = stream.size();
    compression.byteStride = stride;
    compression.count = plain.size() / stride;
    compression.mode = mode;

    const std::uint64_t offset = append(kPlain, plain);
    gltf::GltfBufferView3D& view = document.bufferViews.emplace_back();
    view.buffer = kPlain;
    view.byteOffset = offset;
    view.byteLength = plain.size();
    view.compression = std::move(compression);
    return view;
}

std::uint64_t ModelAccessors3D::append(std::size_t buffer, std::span<const std::uint8_t> bytes) {
    gltf::GltfBuffer3D& target = document.buffers[buffer];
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
