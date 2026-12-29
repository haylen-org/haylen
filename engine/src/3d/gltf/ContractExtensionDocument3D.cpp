#include "3d/gltf/ContractExtensionDocument3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <vector>

#include "3d/gltf/FormatNames3D.hpp"
#include "core/VariantJson.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::gltf {

std::size_t ContractExtensionDocument3D::find(std::uint64_t index, std::size_t count, std::string_view kind) {
    if (index >= count) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The document has no {} {}, since it holds {}.", kind, index, count));
    }

    return static_cast<std::size_t>(index);
}

const GltfAccessor3D& ContractExtensionDocument3D::findAccessor(std::uint64_t accessor) const {
    const std::vector<GltfAccessor3D>& accessors = target.getDocument().accessors;
    return accessors[find(accessor, accessors.size(), "accessor")];
}

const GltfMesh3D::Primitive& ContractExtensionDocument3D::findPrimitive(std::uint64_t mesh, std::uint64_t primitive) const {
    const std::vector<GltfMesh3D>& meshes = target.getDocument().meshes;
    const std::vector<GltfMesh3D::Primitive>& primitives = meshes[find(mesh, meshes.size(), "mesh")].primitives;
    return primitives[find(primitive, primitives.size(), "primitive")];
}

void ContractExtensionDocument3D::raiseRefusal() const {
    if (refusal) {
        std::rethrow_exception(refusal);
    }
}

template <typename Body> decltype(auto) ContractExtensionDocument3D::keepRefusal(Body&& body) {
    try {
        return body();
    } catch (const GltfReadError3D&) {
        refusal = std::current_exception();
        throw;
    }
}

std::string_view ContractExtensionDocument3D::getFile() noexcept {
    return target.getDocument().file;
}

std::span<const std::byte> ContractExtensionDocument3D::getBytes(std::uint64_t bufferView) {
    const std::size_t place = find(bufferView, target.getDocument().bufferViews.size(), "buffer view");
    return std::as_bytes(keepRefusal([&] { return target.getBytes(place); }));
}

ExtensionDocument3DClient::Accessor ContractExtensionDocument3D::getAccessor(std::uint64_t accessor) {
    const GltfAccessor3D& found = findAccessor(accessor);
    return {
        .componentType = static_cast<std::uint32_t>(FormatNames3D::getComponentTypeCode(found.componentType)),
        .type = FormatNames3D::AccessorTypes::name(found.type),
        .components = static_cast<std::uint32_t>(found.getComponentCount()),
        .normalized = found.normalized,
        .count = found.count,
        .hasBufferView = found.bufferView.has_value(),
        .bufferView = found.bufferView.value_or(0),
        .byteOffset = found.byteOffset,
    };
}

std::int64_t ContractExtensionDocument3D::getIndices(std::uint64_t mesh, std::uint64_t primitive) {
    const std::optional<std::size_t>& indices = findPrimitive(mesh, primitive).indices;
    return indices ? static_cast<std::int64_t>(*indices) : -1;
}

void ContractExtensionDocument3D::listAttributes(std::uint64_t mesh, std::uint64_t primitive, HaylenSink attributes) {
    for (const GltfMesh3D::Attribute& attribute : findPrimitive(mesh, primitive).attributes) {
        const HaylenGltfExtensionDocument3DAttribute item = ExtensionDocument3DClient::Attribute::toC({.name = attribute.name, .accessor = attribute.accessor});
        attributes.write(attributes.user, &item);
    }
}

// The size of the view is checked before a number is read, so a count that the file makes up never makes room for its numbers.
void ContractExtensionDocument3D::readFloats(std::uint64_t accessor, varn_dataview* memory) {
    const GltfAccessor3D& found = findAccessor(accessor);
    const varn::dataview::DataView view = varn::dataview::DataView::share(memory);
    const std::size_t element = found.getComponentCount() * sizeof(float);
    if (view.size() % element != 0 || view.size() / element != found.count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The view of {} bytes cannot take the {} elements of accessor {}, which take {} bytes each as floats.", view.size(), found.count, accessor, element));
    }

    const std::vector<float> values = keepRefusal([&] { return AccessorReader3D::readFloats(target.getDocument(), static_cast<std::size_t>(accessor)); });
    std::ranges::copy(std::as_bytes(std::span(values)), view.data());
}

std::uint64_t ContractExtensionDocument3D::addBufferView(std::span<const std::byte> bytes, std::uint32_t byteStride) {
    const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
    try {
        return keepRefusal([&] { return target.addBufferView(std::vector<std::uint8_t>(first, first + bytes.size()), byteStride); });
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void ContractExtensionDocument3D::setAccessorView(std::uint64_t accessor, std::uint64_t bufferView, std::uint64_t byteOffset) {
    const GltfDocument3D& document = target.getDocument();
    target.setAccessorView(find(accessor, document.accessors.size(), "accessor"), find(bufferView, document.bufferViews.size(), "buffer view"), byteOffset);
}

void ContractExtensionDocument3D::setData(const core::Variant& data) {
    try {
        value = core::VariantJson::toJson(data);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

} // namespace haylen::gltf
