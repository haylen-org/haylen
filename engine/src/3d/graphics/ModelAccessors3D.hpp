#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/3d/gltf/Accessor.hpp"
#include "haylen/3d/gltf/BufferView.hpp"
#include "haylen/3d/gltf/Document.hpp"

namespace haylen::graphics3d {

// Adds data to the one buffer of a glTF document that the engine makes, each list in a buffer view of its own on a boundary of four bytes, with an accessor that reads it.
class ModelAccessors3D final {
  public:
    // What reads the numbers: the vertices of a mesh or the copies of a node, or the clips and skins, whose views name no target.
    enum class Use : std::uint8_t {
        Vertices,
        Values,
    };

    // Gives the document its buffer.
    explicit ModelAccessors3D(gltf::Document& target);

    // Each returns the accessor of the data. The bounds are the least and the greatest value of each component, which glTF asks of positions and of the times of keys.
    std::size_t addFloats(std::span<const float> values, gltf::Accessor::Type type, Use use, bool bounds = false);
    std::size_t addJoints(std::span<const std::uint16_t> values);
    std::size_t addFlags(std::span<const std::uint8_t> values);

    // The indices of triangles over a count of vertices, in 16 bits where they fit, whose highest value glTF keeps for the restart of strips.
    std::size_t addIndices(std::span<const std::uint32_t> values, std::size_t vertexCount);

    // Adds bytes that no accessor reads, such as an encoded image, and returns their buffer view.
    std::size_t addBytes(std::span<const std::byte> bytes, std::optional<gltf::BufferView::Target> target = std::nullopt);

  private:
    static constexpr std::size_t kMaxShortVertices = 65535;

    [[nodiscard]] static gltf::Accessor makeAccessor(gltf::Accessor::ComponentType componentType, gltf::Accessor::Type type, std::size_t count);
    std::size_t addAccessor(gltf::Accessor accessor, std::span<const std::byte> bytes, std::optional<gltf::BufferView::Target> target);

    gltf::Document& document;
};

} // namespace haylen::graphics3d
