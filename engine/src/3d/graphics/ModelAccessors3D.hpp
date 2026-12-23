#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "3d/gltf/MeshoptEncoder.hpp"
#include "haylen/3d/gltf/Accessor.hpp"
#include "haylen/3d/gltf/BufferView.hpp"
#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/graphics/ModelExport3D.hpp"

namespace haylen::graphics3d {

// Adds data to the buffer of a glTF document that the engine makes, each list in a buffer view of its own on a boundary of four bytes, with an accessor that reads it, in the bits and the compression that an export asks for.
class ModelAccessors3D final {
  public:
    // What the numbers are: the unit vectors of vertices, the fractions of vertices, such as their colors, other numbers of vertices, or those of copies, clips and skins, whose views name no target. An export that quantizes keeps the first two in fewer bits.
    enum class Use : std::uint8_t {
        Directions,
        Fractions,
        Vertices,
        Values,
    };

    // Gives the document its buffers.
    ModelAccessors3D(gltf::Document& target, const ModelExport3D& options);

    [[nodiscard]] bool isQuantized() const noexcept {
        return quantize;
    }

    // Each returns the accessor of the data. The bounds are the least and the greatest value of each component, which glTF asks of positions and of the times of keys.
    std::size_t addFloats(std::span<const float> values, gltf::Accessor::Type type, Use use, bool bounds = false);
    std::size_t addJoints(std::span<const std::uint16_t> values);
    std::size_t addWeights(std::span<const std::uint8_t> values);
    std::size_t addFlags(std::span<const std::uint8_t> values);

    // The indices of triangles over a count of vertices, in 16 bits where they fit, whose highest value glTF keeps for the restart of strips.
    std::size_t addIndices(std::span<const std::uint32_t> values, std::size_t vertexCount);

    // Adds bytes that no accessor reads, such as an encoded image, and returns their buffer view.
    std::size_t addBytes(std::span<const std::byte> bytes);

  private:
    static constexpr std::size_t kMaxShortVertices = 65535;

    // The buffer of the file, and the one that holds the plain bytes of the streams, which the file names without its bytes.
    static constexpr std::size_t kFile = 0;
    static constexpr std::size_t kPlain = 1;

    [[nodiscard]] static gltf::Accessor makeAccessor(gltf::Accessor::ComponentType componentType, gltf::Accessor::Type type, std::size_t count);
    std::size_t addNormalized(gltf::Accessor::ComponentType componentType, gltf::Accessor::Type type, std::size_t count, std::span<const std::byte> bytes);
    std::size_t addAccessor(gltf::Accessor accessor, std::span<const std::byte> bytes, std::optional<gltf::BufferView::Target> target);
    gltf::BufferView& addView(std::span<const std::byte> bytes);
    gltf::BufferView& addStream(std::span<const std::byte> bytes, gltf::MeshoptEncoder::Mode mode, std::uint32_t stride);

    // Puts bytes on the next boundary of four bytes of a buffer and returns where they start.
    std::uint64_t append(std::size_t buffer, std::span<const std::uint8_t> bytes);
    void requireExtension(std::string_view name);

    gltf::Document& document;
    bool quantize = false;
    bool compress = false;
};

} // namespace haylen::graphics3d
