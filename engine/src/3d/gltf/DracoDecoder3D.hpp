#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "3d/gltf/Diagnostics3D.hpp"
#include "3d/gltf/ValueMeter3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"

namespace draco {
class DecoderBuffer;
class Mesh;
class MeshDecoder;
} // namespace draco

namespace haylen::gltf {

// Decodes the meshes that the extension `KHR_draco_mesh_compression` compresses into the accessors of the attributes and the indices of their primitives, after the reader loaded the buffers and before it checks the data of the accessors. The decoded data goes into one buffer after the buffers of the file, with one buffer view for each accessor, and a primitive drawn as a strip of triangles becomes a list, since a Draco mesh holds its triangles one by one. It refuses data that does not decode, data that asks for more than the accessors hold, before it makes room for it, and an attribute or a count that the data does not give. An accessor that several compressed meshes share, such as the indices that a tool wrote once for meshes with the same triangles, gets a copy for each other mesh after the accessors of the file, since the data of each one orders its vertices anew. It returns the step of the quantization of every accessor, the most that a decoded value of an attribute differs from the value that the file was made from, and zero for an accessor that Draco did not quantize.
class DracoDecoder3D final {
  public:
    [[nodiscard]] static std::vector<double> decode(GltfDocument3D& document, const GltfLimits3D& limits, ValueMeter3D& meter, const Diagnostics3D& diagnostics);

  private:
    // One accessor that a decoded mesh fills, from the attribute with an id of the Draco data of a buffer view, or from its triangles, with the place of its bytes in the buffer of decoded data.
    struct Fill {
        std::size_t accessor = 0;
        std::size_t bufferView = 0;
        std::optional<std::uint32_t> attribute;
        std::string owner;
        std::uint64_t byteOffset = 0;
        std::uint32_t byteStride = 0;
    };

    // A decoded mesh with the decoder that keeps the quantized form of its attributes, which tells how far the quantization moved their values.
    struct Decoded {
        std::unique_ptr<draco::MeshDecoder> decoder;
        std::unique_ptr<draco::Mesh> mesh;
    };

    DracoDecoder3D(GltfDocument3D& target, const GltfLimits3D& readerLimits, ValueMeter3D& valueMeter, const Diagnostics3D& documentDiagnostics);

    // Gathers the accessors that the compressed meshes fill, ordered by the buffer view of their data, and gives each primitive the accessors of its own data.
    void collect();
    // Returns the accessor that holds what the data gives for the accessor of the file, a copy of it once other data fills it.
    [[nodiscard]] std::size_t addFill(std::size_t accessor, std::size_t bufferView, std::optional<std::uint32_t> attribute, const std::string& owner);
    // Places the bytes of every accessor in the buffer of decoded data and returns its length, within what the reader takes.
    [[nodiscard]] std::uint64_t layOut();
    [[nodiscard]] Decoded decodeMesh(std::size_t bufferView, std::span<const Fill> group) const;
    // Decodes the data with the decoder of its method, within what the accessors of its group of fills hold, and names the problem of data that does not decode.
    template <typename Base> [[nodiscard]] Decoded decodeWithin(draco::DecoderBuffer& buffer, std::size_t bufferView, std::span<const Fill> group, const std::string& problem) const;
    [[nodiscard]] static double getStep(Decoded& decoded, const Fill& fill);
    void fillAttribute(const draco::Mesh& mesh, const Fill& fill, std::span<std::uint8_t> target) const;
    void fillIndices(const draco::Mesh& mesh, const Fill& fill, std::span<std::uint8_t> target) const;
    template <typename T> void writeAttribute(const draco::Mesh& mesh, const Fill& fill, std::span<std::uint8_t> target) const;
    template <typename T> static void writeIndices(const draco::Mesh& mesh, std::span<std::uint8_t> target);

    GltfDocument3D& document;
    const GltfLimits3D& limits;
    ValueMeter3D& meter;
    const Diagnostics3D& diagnostics;
    std::vector<Fill> fills;

    // The accessor that holds each part of the compressed data, by the accessor of the file, the buffer view and the id of the attribute, and which accessors of the file some data already fills.
    std::map<std::tuple<std::size_t, std::size_t, std::optional<std::uint32_t>>, std::size_t> accessorOfData;
    std::vector<bool> filled;
};

} // namespace haylen::gltf
