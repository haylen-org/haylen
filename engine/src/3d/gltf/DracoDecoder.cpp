#include "3d/gltf/DracoDecoder.hpp"

#include <draco/compression/decode.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <utility>

namespace haylen::gltf {

using Problem = ReadError::Problem;
using Component = Accessor::ComponentType;

DracoDecoder::DracoDecoder(Document& target, const Limits& readerLimits, const Diagnostics& documentDiagnostics) : document(target), limits(readerLimits), diagnostics(documentDiagnostics) {}

void DracoDecoder::decode(Document& document, const Limits& limits, const Diagnostics& diagnostics) {
    DracoDecoder decoder(document, limits, diagnostics);
    decoder.collect();
    if (decoder.fills.empty()) {
        return;
    }

    Buffer decoded;
    decoded.storage = Buffer::Storage::Decoded;
    decoded.byteLength = decoder.layOut();
    decoded.data.resize(static_cast<std::size_t>(decoded.byteLength));

    // Each buffer view of Draco data decodes once, however many primitives and accessors it fills.
    std::vector<std::size_t> views;
    for (const Fill& fill : decoder.fills) {
        if (std::ranges::find(views, fill.bufferView) == views.end()) {
            views.push_back(fill.bufferView);
        }
    }

    for (const std::size_t view : views) {
        const std::unique_ptr<draco::Mesh> mesh = decoder.decodeMesh(view);
        for (const Fill& fill : decoder.fills) {
            if (fill.bufferView != view) {
                continue;
            }

            const Accessor& accessor = document.accessors[fill.accessor];
            const std::span<std::uint8_t> target = std::span(decoded.data).subspan(static_cast<std::size_t>(fill.byteOffset), static_cast<std::size_t>(accessor.count * fill.byteStride));
            if (fill.attribute) {
                decoder.fillAttribute(*mesh, fill, target);
            } else {
                decoder.fillIndices(*mesh, fill, target);
            }
        }
    }

    const std::size_t buffer = document.buffers.size();
    document.buffers.push_back(std::move(decoded));
    for (const Fill& fill : decoder.fills) {
        Accessor& accessor = document.accessors[fill.accessor];
        BufferView view;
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

    for (Mesh& mesh : document.meshes) {
        for (Mesh::Primitive& primitive : mesh.primitives) {
            if (primitive.draco) {
                primitive.mode = Mesh::Primitive::Mode::Triangles;
            }
        }
    }
}

void DracoDecoder::collect() {
    for (std::size_t meshIndex = 0; meshIndex < document.meshes.size(); ++meshIndex) {
        const Mesh& mesh = document.meshes[meshIndex];
        for (std::size_t index = 0; index < mesh.primitives.size(); ++index) {
            const Mesh::Primitive& primitive = mesh.primitives[index];
            if (!primitive.draco) {
                continue;
            }

            const std::string owner = Diagnostics::item("primitive", index, Diagnostics::item("mesh", meshIndex));
            const Mesh::Primitive::Draco& draco = *primitive.draco;
            for (const Mesh::Primitive::Draco::Attribute& attribute : draco.attributes) {
                addFill(*primitive.findAttribute(attribute.name), draco.bufferView, attribute.id, "the attribute \"" + attribute.name + "\" of " + owner);
            }

            addFill(*primitive.indices, draco.bufferView, std::nullopt, "the indices of " + owner);
        }
    }
}

void DracoDecoder::addFill(std::size_t accessor, std::size_t bufferView, std::optional<std::uint32_t> attribute, const std::string& owner) {
    const auto found = std::ranges::find(fills, accessor, &Fill::accessor);
    if (found == fills.end()) {
        fills.push_back(Fill{.accessor = accessor, .bufferView = bufferView, .attribute = attribute, .owner = owner});
        return;
    }

    if (found->bufferView != bufferView || found->attribute != attribute) {
        diagnostics.invalid(Problem::UsageConflict, "accessor " + std::to_string(accessor) + " holds both " + found->owner + " and " + owner + ", which compressed meshes give different data");
    }
}

std::uint64_t DracoDecoder::layOut() {
    std::uint64_t held = 0;
    for (const Buffer& buffer : document.buffers) {
        held += buffer.byteLength;
    }

    // Every vertex starts on a boundary of four bytes, as the attributes of glTF need, and the offsets keep it.
    std::uint64_t length = 0;
    for (Fill& fill : fills) {
        const Accessor& accessor = document.accessors[fill.accessor];
        const std::uint64_t elementSize = accessor.getElementSize();
        fill.byteStride = static_cast<std::uint32_t>(fill.attribute ? (elementSize + 3) / 4 * 4 : elementSize);
        fill.byteOffset = length;
        const std::uint64_t room = limits.maxBufferBytes - std::min(limits.maxBufferBytes, held + length);
        if (accessor.count > room / fill.byteStride) {
            diagnostics.refuse(Problem::LimitExceeded, "decodes compressed meshes into more than the " + std::to_string(limits.maxBufferBytes) + " bytes of buffers the reader takes from one file", "Split the model into smaller files.");
        }

        length += (accessor.count * fill.byteStride + 3) / 4 * 4;
    }

    return length;
}

std::unique_ptr<draco::Mesh> DracoDecoder::decodeMesh(std::size_t bufferView) const {
    const BufferView& view = document.bufferViews[bufferView];
    const std::span<const std::uint8_t> bytes = std::span<const std::uint8_t>(document.buffers[view.buffer].data).subspan(static_cast<std::size_t>(view.byteOffset), static_cast<std::size_t>(view.byteLength));
    draco::DecoderBuffer buffer;
    buffer.Init(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    draco::Decoder decoder;
    draco::StatusOr<std::unique_ptr<draco::Mesh>> mesh = decoder.DecodeMeshFromBuffer(&buffer);
    if (!mesh.ok()) {
        diagnostics.invalid(Problem::CompressedData, "the Draco data of buffer view " + std::to_string(bufferView) + " does not decode into a mesh");
    }

    return std::move(mesh).value();
}

void DracoDecoder::fillAttribute(const draco::Mesh& mesh, const Fill& fill, std::span<std::uint8_t> target) const {
    const Accessor& accessor = document.accessors[fill.accessor];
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
    }
}

template <typename T> void DracoDecoder::writeAttribute(const draco::Mesh& mesh, const Fill& fill, std::span<std::uint8_t> target) const {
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

void DracoDecoder::fillIndices(const draco::Mesh& mesh, const Fill& fill, std::span<std::uint8_t> target) const {
    const Accessor& accessor = document.accessors[fill.accessor];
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

template <typename T> void DracoDecoder::writeIndices(const draco::Mesh& mesh, std::span<std::uint8_t> target) {
    for (draco::FaceIndex face(0); face < mesh.num_faces(); ++face) {
        const draco::Mesh::Face& corners = mesh.face(face);
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            const auto index = static_cast<T>(corners[corner].value());
            std::memcpy(target.data() + (static_cast<std::size_t>(face.value()) * 3 + corner) * sizeof(T), &index, sizeof(T));
        }
    }
}

} // namespace haylen::gltf
