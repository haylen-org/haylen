#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "3d/gltf/MeshoptEncoder3D.hpp"
#include "haylen/3d/gltf/DracoEncoder3D.hpp"
#include "haylen/3d/gltf/GltfAccessor3D.hpp"
#include "haylen/3d/gltf/GltfBufferView3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"
#include "haylen/3d/graphics/ModelExport3D.hpp"

namespace haylen::graphics3d {

// Adds data to the buffer of a glTF document that the engine makes, each list in a buffer view of its own on a boundary of four bytes, with an accessor that reads it, in the bits and the compression that an export asks for.
class ModelAccessors3D final {
  public:
    // What the numbers are: the unit vectors of vertices, the fractions of vertices, such as their colors, other numbers of vertices, the differences of their morph targets, or those of copies, clips and skins, whose views name no target. An export that quantizes keeps the first two in fewer bits.
    enum class Use : std::uint8_t {
        Directions,
        Fractions,
        Vertices,
        Differences,
        Values,
    };

    // Gives the document its buffers. The encoder compresses the triangles of an export with Draco, and is null in every other one.
    ModelAccessors3D(gltf::GltfDocument3D& target, const ModelExport3D& options, const gltf::DracoEncoder3D* encoder);

    [[nodiscard]] bool isQuantized() const noexcept {
        return quantize;
    }

    // Each returns the accessor of the data. The bounds are the least and the greatest value of each component, which glTF asks of positions and of the times of keys.
    std::size_t addFloats(std::span<const float> values, gltf::GltfAccessor3D::Type type, Use use, bool bounds = false);
    std::size_t addJoints(std::span<const std::uint16_t> values);
    std::size_t addWeights(std::span<const std::uint8_t> values);
    std::size_t addFlags(std::span<const std::uint8_t> values);

    // The indices of triangles over a count of vertices, in 16 bits where they fit, whose highest value glTF keeps for the restart of strips.
    std::size_t addIndices(std::span<const std::uint32_t> values, std::size_t vertexCount);

    // Adds bytes that no accessor reads, such as an encoded image, and returns their buffer view.
    std::size_t addBytes(std::span<const std::byte> bytes);

    // Compresses the triangles of a primitive whose attributes, targets and indices stand in the document, in an export with Draco.
    void compressTriangles(gltf::GltfMesh3D::Primitive& primitive);

  private:
    static constexpr std::size_t kMaxShortVertices = 65535;

    // The buffer of the file, and the one that holds the plain bytes of what the file holds compressed, whose bytes the file leaves out.
    static constexpr std::size_t kFile = 0;
    static constexpr std::size_t kPlain = 1;

    // The part of a file that an accessor belongs to, which gives its view a target. The vertices and the indices of triangles are what Draco compresses.
    enum class Part : std::uint8_t {
        Vertices,
        Indices,
        Differences,
        Values,
    };

    [[nodiscard]] static gltf::GltfAccessor3D makeAccessor(gltf::GltfAccessor3D::ComponentType componentType, gltf::GltfAccessor3D::Type type, std::size_t count);
    std::size_t addNormalized(gltf::GltfAccessor3D::ComponentType componentType, gltf::GltfAccessor3D::Type type, std::size_t count, std::span<const std::byte> bytes);
    std::size_t addAccessor(gltf::GltfAccessor3D accessor, std::span<const std::byte> bytes, Part part);
    gltf::GltfBufferView3D& addView(std::span<const std::byte> bytes, std::size_t buffer);
    gltf::GltfBufferView3D& addStream(std::span<const std::byte> bytes, gltf::MeshoptEncoder3D::Mode mode, std::uint32_t stride);

    // Puts bytes on the next boundary of four bytes of a buffer and returns where they start.
    std::uint64_t append(std::size_t buffer, std::span<const std::uint8_t> bytes);
    void requireExtension(std::string_view name);

    gltf::GltfDocument3D& document;
    bool quantize = false;
    bool streams = false;
    const gltf::DracoEncoder3D* draco = nullptr;
};

} // namespace haylen::graphics3d
