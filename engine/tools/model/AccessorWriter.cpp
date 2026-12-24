#include "model/AccessorWriter.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <utility>

#include "3d/gltf/Quantizer3D.hpp"

namespace haylen::tools::model {

GltfRepacker::Data AccessorWriter::writeFloats(std::span<const float> values, gltf::GltfAccessor3D::Type type, std::size_t count, bool bounds, GltfRepacker::Use use) {
    const std::size_t components = gltf::GltfAccessor3D::getComponentCount(type);
    GltfRepacker::Data data{.componentType = gltf::GltfAccessor3D::ComponentType::Float, .type = type, .normalized = false, .count = count, .bytes = std::vector<std::uint8_t>(values.size() * sizeof(float)), .min = {}, .max = {}, .use = use};
    std::memcpy(data.bytes.data(), values.data(), data.bytes.size());
    if (!bounds) {
        return data;
    }

    data.min.assign(components, std::numeric_limits<double>::max());
    data.max.assign(components, std::numeric_limits<double>::lowest());
    for (std::size_t value = 0; value < values.size(); ++value) {
        data.min[value % components] = std::min(data.min[value % components], static_cast<double>(values[value]));
        data.max[value % components] = std::max(data.max[value % components], static_cast<double>(values[value]));
    }
    return data;
}

GltfRepacker::Data AccessorWriter::writeNormalized(std::span<const float> values, gltf::GltfAccessor3D::Type type, std::size_t count, gltf::GltfAccessor3D::ComponentType componentType, GltfRepacker::Use use) {
    std::vector<std::uint8_t> bytes = componentType == gltf::GltfAccessor3D::ComponentType::Byte ? asBytes(std::span<const std::int8_t>(gltf::Quantizer3D::toSignedBytes(values))) : asBytes(std::span<const std::uint16_t>(gltf::Quantizer3D::toShorts(values)));
    return {.componentType = componentType, .type = type, .normalized = true, .count = count, .bytes = std::move(bytes), .min = {}, .max = {}, .use = use};
}

} // namespace haylen::tools::model
