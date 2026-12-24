#include "3d/gltf/DracoDecoder3D.hpp"

#include <draco/attributes/attribute_quantization_transform.h>
#include <draco/compression/decode.h>
#include <draco/compression/mesh/mesh_edgebreaker_decoder.h>
#include <draco/compression/mesh/mesh_sequential_decoder.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <utility>

#include "3d/gltf/BoundedDracoDecoder3D.hpp"

namespace haylen::gltf {

using Problem = GltfReadError3D::Problem;
using Component = GltfAccessor3D::ComponentType;

DracoDecoder3D::DracoDecoder3D(GltfDocument3D& target, const GltfLimits3D& readerLimits, ValueMeter3D& valueMeter, const Diagnostics3D& documentDiagnostics) : document(target), limits(readerLimits), meter(valueMeter), diagnostics(documentDiagnostics), filled(target.accessors.size()) {}

std::vector<double> DracoDecoder3D::decode(GltfDocument3D& document, const GltfLimits3D& limits, ValueMeter3D& meter, const Diagnostics3D& diagnostics) {
    DracoDecoder3D decoder(document, limits, meter, diagnostics);
    decoder.collect();
    std::vector<double> steps(document.accessors.size(), 0.0);
    if (decoder.fills.empty()) {
        return steps;
    }

    GltfBuffer3D decoded;
    decoded.storage = GltfBuffer3D::Storage::Decoded;
    decoded.byteLength = decoder.layOut();
    decoded.data.resize(static_cast<std::size_t>(decoded.byteLength));

    // Each buffer view of Draco data decodes once, however many primitives and accessors it fills.
    for (auto first = decoder.fills.begin(); first != decoder.fills.end();) {
        const auto end = std::ranges::upper_bound(first, decoder.fills.end(), first->bufferView, {}, &Fill::bufferView);
        const std::span<const Fill> group(first, end);
        Decoded mesh = decoder.decodeMesh(first->bufferView, group);
        for (const Fill& fill : group) {
            const GltfAccessor3D& accessor = document.accessors[fill.accessor];
            const std::span<std::uint8_t> target = std::span(decoded.data).subspan(static_cast<std::size_t>(fill.byteOffset), static_cast<std::size_t>(accessor.count * fill.byteStride));
            if (fill.attribute) {
                decoder.fillAttribute(*mesh.mesh, fill, target);
                steps[fill.accessor] = getStep(mesh, fill);
            } else {
                decoder.fillIndices(*mesh.mesh, fill, target);
            }
        }

        first = end;
    }

    const std::size_t buffer = document.buffers.size();
    document.buffers.push_back(std::move(decoded));
    for (const Fill& fill : decoder.fills) {
        GltfAccessor3D& accessor = document.accessors[fill.accessor];
        GltfBufferView3D view;
        view.buffer = buffer;
        view.byteOffset = fill.byteOffset;
        view.byteLength = accessor.count * fill.byteStride;
        if (fill.attribute && fill.byteStride != accessor.getElementSize()) {
            view.byteStride = fill.byteStride;
        }

        accessor.bufferView = document.bufferViews.size();
        accessor.byteOffset = 0;
        document.bufferViews.push_back(std::move(view));
    }

    for (GltfMesh3D& mesh : document.meshes) {
        for (GltfMesh3D::Primitive& primitive : mesh.primitives) {
            if (primitive.draco) {
                primitive.mode = GltfMesh3D::Primitive::Mode::Triangles;
            }
        }
    }

    return steps;
}

void DracoDecoder3D::collect() {
    for (std::size_t meshIndex = 0; meshIndex < document.meshes.size(); ++meshIndex) {
        GltfMesh3D& mesh = document.meshes[meshIndex];
        for (std::size_t index = 0; index < mesh.primitives.size(); ++index) {
            GltfMesh3D::Primitive& primitive = mesh.primitives[index];
            if (!primitive.draco) {
                continue;
            }

            const std::string owner = Diagnostics3D::item("primitive", index, Diagnostics3D::item("mesh", meshIndex));
            const GltfMesh3D::Primitive::Draco& draco = *primitive.draco;
            for (const GltfMesh3D::Primitive::Draco::Attribute& attribute : draco.attributes) {
                std::size_t& accessor = std::ranges::lower_bound(primitive.attributes, attribute.name, {}, &GltfMesh3D::Attribute::name)->accessor;
                accessor = addFill(accessor, draco.bufferView, attribute.id, "the attribute \"" + attribute.name + "\" of " + owner);
            }

            primitive.indices = addFill(*primitive.indices, draco.bufferView, std::nullopt, "the indices of " + owner);
        }
    }

    std::ranges::stable_sort(fills, {}, &Fill::bufferView);
}

std::size_t DracoDecoder3D::addFill(std::size_t accessor, std::size_t bufferView, std::optional<std::uint32_t> attribute, const std::string& owner) {
    const auto [entry, added] = accessorOfData.try_emplace({accessor, bufferView, attribute}, accessor);
    if (!added) {
        return entry->second;
    }

    if (filled[accessor]) {
        const GltfAccessor3D& shared = document.accessors[accessor];
        GltfAccessor3D copy{.componentType = shared.componentType, .normalized = shared.normalized, .count = shared.count, .type = shared.type, .min = shared.min, .max = shared.max};
        entry->second = document.accessors.size();
        document.accessors.push_back(std::move(copy));
    }

    filled[accessor] = true;
    fills.push_back(Fill{.accessor = entry->second, .bufferView = bufferView, .attribute = attribute, .owner = owner});
    return entry->second;
}

std::uint64_t DracoDecoder3D::layOut() {
    std::uint64_t held = 0;
    for (const GltfBuffer3D& buffer : document.buffers) {
        held += buffer.byteLength;
    }

    // Every vertex starts on a boundary of four bytes, as the attributes of glTF need, and the offsets keep it.
    std::uint64_t length = 0;
    for (Fill& fill : fills) {
        const GltfAccessor3D& accessor = document.accessors[fill.accessor];
        const std::uint64_t elementSize = accessor.getElementSize();
        fill.byteStride = static_cast<std::uint32_t>(fill.attribute ? (elementSize + 3) / 4 * 4 : elementSize);
        fill.byteOffset = length;
        const std::uint64_t room = limits.maxBufferBytes - std::min(limits.maxBufferBytes, held + length);
        if (accessor.count > room / fill.byteStride) {
            diagnostics.exceed("maxBufferBytes", limits.maxBufferBytes, "decodes its compressed meshes into too many bytes");
        }

        length += (accessor.count * fill.byteStride + 3) / 4 * 4;
    }

    return length;
}

// The decoder of the method that the header names decodes the mesh and keeps the quantized form of its attributes, which the decoder of the whole format drops.
DracoDecoder3D::Decoded DracoDecoder3D::decodeMesh(std::size_t bufferView, std::span<const Fill> group) const {
    const GltfBufferView3D& view = document.bufferViews[bufferView];
    const std::span<const std::uint8_t> bytes = std::span<const std::uint8_t>(document.buffers[view.buffer].data).subspan(static_cast<std::size_t>(view.byteOffset), static_cast<std::size_t>(view.byteLength));
    draco::DecoderBuffer buffer;
    buffer.Init(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    const std::string problem = "the Draco data of buffer view " + std::to_string(bufferView) + " does not decode into a mesh";

    draco::DecoderBuffer headerBuffer(buffer);
    draco::DracoHeader header;
    if (!draco::PointCloudDecoder::DecodeHeader(&headerBuffer, &header).ok() || header.encoder_type != draco::TRIANGULAR_MESH) {
        diagnostics.invalid(Problem::CompressedData, problem);
    }

    if (header.encoder_method == draco::MESH_EDGEBREAKER_ENCODING) {
        return decodeWithin<draco::MeshEdgebreakerDecoder>(buffer, bufferView, group, problem);
    }

    if (header.encoder_method == draco::MESH_SEQUENTIAL_ENCODING) {
        return decodeWithin<draco::MeshSequentialDecoder>(buffer, bufferView, group, problem);
    }

    diagnostics.invalid(Problem::CompressedData, problem);
}

template <typename Base> DracoDecoder3D::Decoded DracoDecoder3D::decodeWithin(draco::DecoderBuffer& buffer, std::size_t bufferView, std::span<const Fill> group, const std::string& problem) const {
    using Decoder = BoundedDracoDecoder3D<Base>;
    typename Decoder::Bounds bounds{.attributeBytes = std::min(limits.maxBufferBytes, meter.getRoom())};
    for (const Fill& fill : group) {
        const std::uint64_t count = document.accessors[fill.accessor].count;
        std::uint64_t& most = fill.attribute ? bounds.vertices : bounds.triangles;
        most = std::max(most, fill.attribute ? count : count / 3);
    }

    auto decoder = std::make_unique<Decoder>(bounds);
    auto mesh = std::make_unique<draco::Mesh>();
    const draco::DecoderOptions options;
    if (!decoder->Decode(options, &buffer, mesh.get()).ok()) {
        const std::string data = "the Draco data of buffer view " + std::to_string(bufferView);
        switch (decoder->getExcess()) {
        case Decoder::Excess::None:
            diagnostics.invalid(Problem::CompressedData, problem);
        case Decoder::Excess::Geometry:
            diagnostics.invalid(Problem::CompressedData, data + " gives more triangles or vertices than the accessors of its primitives hold");
        case Decoder::Excess::Attributes:
            if (bounds.attributeBytes < limits.maxBufferBytes) {
                meter.exceed();
            }

            diagnostics.exceed("maxBufferBytes", limits.maxBufferBytes, "holds Draco data in buffer view " + std::to_string(bufferView) + " whose attributes decode into too many bytes");
        }
    }

    meter.take(decoder->getAttributeBytes());

    return {.decoder = std::move(decoder), .mesh = std::move(mesh)};
}

// Quantization stores each component in steps of the range of the attribute, so a decoded value lies within one step of the value that the file was made from.
double DracoDecoder3D::getStep(Decoded& decoded, const Fill& fill) {
    const int id = decoded.mesh->GetAttributeIdByUniqueId(*fill.attribute);
    const draco::PointAttribute* portable = decoded.decoder->GetPortableAttribute(id);
    if (portable == nullptr || portable->GetAttributeTransformData() == nullptr) {
        return 0.0;
    }

    draco::AttributeQuantizationTransform quantization;
    if (quantization.InitFromAttribute(*portable)) {
        const double steps = static_cast<double>((1U << static_cast<std::uint32_t>(quantization.quantization_bits())) - 1U);
        return static_cast<double>(quantization.range()) / steps;
    }

    return 0.0;
}

void DracoDecoder3D::fillAttribute(const draco::Mesh& mesh, const Fill& fill, std::span<std::uint8_t> target) const {
    const GltfAccessor3D& accessor = document.accessors[fill.accessor];
    const draco::PointAttribute* attribute = mesh.GetAttributeByUniqueId(*fill.attribute);
    if (attribute == nullptr) {
        diagnostics.invalid(Problem::CompressedData, "the Draco data of buffer view " + std::to_string(fill.bufferView) + " holds no attribute with the id " + std::to_string(*fill.attribute) + " that " + fill.owner + " names");
    }

    if (static_cast<std::size_t>(attribute->num_components()) != accessor.getComponentCount()) {
        diagnostics.invalid(Problem::CompressedData, "the Draco data of " + fill.owner + " gives " + std::to_string(attribute->num_components()) + " components for each vertex, while accessor " + std::to_string(fill.accessor) + " holds " + std::to_string(accessor.getComponentCount()));
    }

    if (mesh.num_points() != accessor.count) {
        diagnostics.invalid(Problem::CompressedData, "the Draco data of " + fill.owner + " gives " + std::to_string(mesh.num_points()) + " vertices, while accessor " + std::to_string(fill.accessor) + " holds " + std::to_string(accessor.count));
    }

    switch (accessor.componentType) {
    case Component::Byte:
        writeAttribute<std::int8_t>(mesh, fill, target);
        break;
    case Component::UnsignedByte:
        writeAttribute<std::uint8_t>(mesh, fill, target);
        break;
    case Component::Short:
        writeAttribute<std::int16_t>(mesh, fill, target);
        break;
    case Component::UnsignedShort:
        writeAttribute<std::uint16_t>(mesh, fill, target);
        break;
    case Component::UnsignedInt:
        writeAttribute<std::uint32_t>(mesh, fill, target);
        break;
    case Component::Float:
        writeAttribute<float>(mesh, fill, target);
        break;
    case Component::Double:
        writeAttribute<double>(mesh, fill, target);
        break;
    }
}

template <typename T> void DracoDecoder3D::writeAttribute(const draco::Mesh& mesh, const Fill& fill, std::span<std::uint8_t> target) const {
    const draco::PointAttribute& attribute = *mesh.GetAttributeByUniqueId(*fill.attribute);
    const std::size_t components = document.accessors[fill.accessor].getComponentCount();
    std::array<T, 16> values{};
    for (draco::PointIndex point(0); point < mesh.num_points(); ++point) {
        if (!attribute.ConvertValue<T>(attribute.mapped_index(point), static_cast<std::int8_t>(components), values.data())) {
            diagnostics.invalid(Problem::CompressedData, "the Draco data of " + fill.owner + " holds values that its accessor cannot take");
        }

        std::memcpy(target.data() + static_cast<std::size_t>(point.value()) * fill.byteStride, values.data(), components * sizeof(T));
    }
}

void DracoDecoder3D::fillIndices(const draco::Mesh& mesh, const Fill& fill, std::span<std::uint8_t> target) const {
    const GltfAccessor3D& accessor = document.accessors[fill.accessor];
    if (std::uint64_t{mesh.num_faces()} * 3 != accessor.count) {
        diagnostics.invalid(Problem::CompressedData, "the Draco data of " + fill.owner + " gives " + std::to_string(mesh.num_faces()) + " triangles, while accessor " + std::to_string(fill.accessor) + " holds " + std::to_string(accessor.count) + " indices");
    }

    const std::uint64_t highest = accessor.componentType == Component::UnsignedByte ? std::numeric_limits<std::uint8_t>::max() : accessor.componentType == Component::UnsignedShort ? std::numeric_limits<std::uint16_t>::max() : std::numeric_limits<std::uint32_t>::max();
    if (mesh.num_points() > highest + 1) {
        diagnostics.invalid(Problem::CompressedData, "the Draco data of " + fill.owner + " gives " + std::to_string(mesh.num_points()) + " vertices, more than the indices of accessor " + std::to_string(fill.accessor) + " can name");
    }

    if (accessor.componentType == Component::UnsignedByte) {
        writeIndices<std::uint8_t>(mesh, target);
    } else if (accessor.componentType == Component::UnsignedShort) {
        writeIndices<std::uint16_t>(mesh, target);
    } else {
        writeIndices<std::uint32_t>(mesh, target);
    }
}

template <typename T> void DracoDecoder3D::writeIndices(const draco::Mesh& mesh, std::span<std::uint8_t> target) {
    for (draco::FaceIndex face(0); face < mesh.num_faces(); ++face) {
        const draco::Mesh::Face& corners = mesh.face(face);
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            const auto index = static_cast<T>(corners[corner].value());
            std::memcpy(target.data() + (static_cast<std::size_t>(face.value()) * 3 + corner) * sizeof(T), &index, sizeof(T));
        }
    }
}

} // namespace haylen::gltf
