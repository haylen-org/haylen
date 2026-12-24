#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/gltf/GltfAccessor3D.hpp"
#include "model/GltfRepacker.hpp"

namespace haylen::tools::model {

// Turns the attributes of vertices and of points into the elements of the accessors that a preparation adds.
class AccessorWriter final {
  public:
    AccessorWriter() = delete;

    // Floats as they are, with the bounds of each component where the format asks for them.
    [[nodiscard]] static GltfRepacker::Data writeFloats(std::span<const float> values, gltf::GltfAccessor3D::Type type, std::size_t count, bool bounds, GltfRepacker::Use use = GltfRepacker::Use::Vertices);

    // Numbers from -1 to 1 in signed bytes, or numbers from 0 to 1 in 16 bits.
    [[nodiscard]] static GltfRepacker::Data writeNormalized(std::span<const float> values, gltf::GltfAccessor3D::Type type, std::size_t count, gltf::GltfAccessor3D::ComponentType componentType, GltfRepacker::Use use = GltfRepacker::Use::Vertices);

    template <typename T> [[nodiscard]] static std::vector<std::uint8_t> asBytes(std::span<const T> values) {
        const std::span<const std::byte> bytes = std::as_bytes(values);
        const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
        return {first, first + bytes.size()};
    }

    // The floats of a list of vectors or colors, which hold floats alone.
    template <typename T> [[nodiscard]] static std::span<const float> asFloats(const std::vector<T>& values) noexcept {
        return {reinterpret_cast<const float*>(values.data()), values.size() * sizeof(T) / sizeof(float)};
    }
};

} // namespace haylen::tools::model
