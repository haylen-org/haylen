#include "3d/graphics/ModelAccessors3D.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/Buffer.hpp"

namespace haylen::graphics3d {

ModelAccessors3D::ModelAccessors3D(gltf::Document& target) : document(target) {
    document.buffers.emplace_back().storage = gltf::Buffer::Storage::Glb;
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
    gltf::Accessor accessor = makeAccessor(gltf::Accessor::ComponentType::Float, type, values.size() / components);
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

    const std::optional<gltf::BufferView::Target> target = use == Use::Vertices ? std::optional(gltf::BufferView::Target::ArrayBuffer) : std::nullopt;
    return addAccessor(std::move(accessor), std::as_bytes(values), target);
}

std::size_t ModelAccessors3D::addJoints(std::span<const std::uint16_t> values) {
    return addAccessor(makeAccessor(gltf::Accessor::ComponentType::UnsignedShort, gltf::Accessor::Type::Vec4, values.size() / 4), std::as_bytes(values), gltf::BufferView::Target::ArrayBuffer);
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

std::size_t ModelAccessors3D::addBytes(std::span<const std::byte> bytes, std::optional<gltf::BufferView::Target> target) {
    gltf::Buffer& buffer = document.buffers.front();
    buffer.data.resize((buffer.data.size() + 3) / 4 * 4);
    const std::size_t offset = buffer.data.size();
    const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
    buffer.data.insert(buffer.data.end(), first, first + bytes.size());
    buffer.byteLength = buffer.data.size();
    gltf::BufferView& view = document.bufferViews.emplace_back();
    view.byteOffset = offset;
    view.byteLength = bytes.size();
    view.target = target;
    return document.bufferViews.size() - 1;
}

std::size_t ModelAccessors3D::addAccessor(gltf::Accessor accessor, std::span<const std::byte> bytes, std::optional<gltf::BufferView::Target> target) {
    accessor.bufferView = addBytes(bytes, target);
    document.accessors.push_back(std::move(accessor));
    return document.accessors.size() - 1;
}

} // namespace haylen::graphics3d
