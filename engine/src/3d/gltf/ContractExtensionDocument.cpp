#include "3d/gltf/ContractExtensionDocument.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <vector>

#include "3d/gltf/FormatNames.hpp"
#include "core/VariantJson.hpp"
#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/ReadError.hpp"
#include "haylen/core/ContractError.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::gltf {

std::size_t ContractExtensionDocument::find(std::uint64_t index, std::size_t count, std::string_view kind) {
    if (index >= count) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The document has no {} {}, since it holds {}.", kind, index, count));
    }

    return static_cast<std::size_t>(index);
}

const Accessor& ContractExtensionDocument::findAccessor(std::uint64_t accessor) const {
    const std::vector<Accessor>& accessors = target.getDocument().accessors;
    return accessors[find(accessor, accessors.size(), "accessor")];
}

const Mesh::Primitive& ContractExtensionDocument::findPrimitive(std::uint64_t mesh, std::uint64_t primitive) const {
    const std::vector<Mesh>& meshes = target.getDocument().meshes;
    const std::vector<Mesh::Primitive>& primitives = meshes[find(mesh, meshes.size(), "mesh")].primitives;
    return primitives[find(primitive, primitives.size(), "primitive")];
}

void ContractExtensionDocument::raiseRefusal() const {
    if (refusal) {
        std::rethrow_exception(refusal);
    }
}

template <typename Body> decltype(auto) ContractExtensionDocument::keepRefusal(Body&& body) {
    try {
        return body();
    } catch (const ReadError&) {
        refusal = std::current_exception();
        throw;
    }
}

std::string_view ContractExtensionDocument::getFile() noexcept {
    return target.getDocument().file;
}

std::span<const std::byte> ContractExtensionDocument::getBytes(std::uint64_t bufferView) {
    const std::size_t place = find(bufferView, target.getDocument().bufferViews.size(), "buffer view");
    return std::as_bytes(keepRefusal([&] { return target.getBytes(place); }));
}

ExtensionDocumentClient::Accessor ContractExtensionDocument::getAccessor(std::uint64_t accessor) {
    const Accessor& found = findAccessor(accessor);
    return {
        .componentType = static_cast<std::uint32_t>(FormatNames::getComponentTypeCode(found.componentType)),
        .type = FormatNames::AccessorTypes::name(found.type),
        .components = static_cast<std::uint32_t>(found.getComponentCount()),
        .normalized = found.normalized,
        .count = found.count,
        .bufferView = found.bufferView ? static_cast<std::int64_t>(*found.bufferView) : -1,
        .byteOffset = found.byteOffset,
    };
}

std::int64_t ContractExtensionDocument::getIndices(std::uint64_t mesh, std::uint64_t primitive) {
    const std::optional<std::size_t>& indices = findPrimitive(mesh, primitive).indices;
    return indices ? static_cast<std::int64_t>(*indices) : -1;
}

void ContractExtensionDocument::listAttributes(std::uint64_t mesh, std::uint64_t primitive, HaylenSink attributes) {
    for (const Mesh::Attribute& attribute : findPrimitive(mesh, primitive).attributes) {
        const HaylenGltfExtensionDocumentAttribute item = ExtensionDocumentClient::Attribute::toC({.name = attribute.name, .accessor = attribute.accessor});
        attributes.write(attributes.user, &item);
    }
}

// The size of the view is checked before a number is read, so a count that the file makes up never makes room for its numbers.
void ContractExtensionDocument::readFloats(std::uint64_t accessor, varn_dataview* memory) {
    const Accessor& found = findAccessor(accessor);
    const varn::dataview::DataView view = varn::dataview::DataView::share(memory);
    const std::size_t element = found.getComponentCount() * sizeof(float);
    if (view.size() % element != 0 || view.size() / element != found.count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The view of {} bytes cannot take the {} elements of accessor {}, which take {} bytes each as floats.", view.size(), found.count, accessor, element));
    }

    const std::vector<float> values = keepRefusal([&] { return AccessorReader::readFloats(target.getDocument(), static_cast<std::size_t>(accessor)); });
    std::ranges::copy(std::as_bytes(std::span(values)), view.data());
}

std::uint64_t ContractExtensionDocument::addBufferView(std::span<const std::byte> bytes, std::uint32_t byteStride) {
    const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
    try {
        return keepRefusal([&] { return target.addBufferView(std::vector<std::uint8_t>(first, first + bytes.size()), byteStride); });
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void ContractExtensionDocument::setAccessorView(std::uint64_t accessor, std::uint64_t bufferView, std::uint64_t byteOffset) {
    const Document& document = target.getDocument();
    target.setAccessorView(find(accessor, document.accessors.size(), "accessor"), find(bufferView, document.bufferViews.size(), "buffer view"), byteOffset);
}

void ContractExtensionDocument::setData(const core::Variant& data) {
    try {
        value = core::VariantJson::toJson(data);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

} // namespace haylen::gltf
