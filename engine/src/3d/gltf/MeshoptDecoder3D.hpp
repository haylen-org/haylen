#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "3d/gltf/Diagnostics3D.hpp"
#include "3d/gltf/ValueMeter3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"

namespace haylen::gltf {

// Decodes the buffer views that the extensions `EXT_meshopt_compression` and `KHR_meshopt_compression` compress, each into its own bytes, after the reader loaded the buffers and before it checks the data of the accessors. It refuses a stream that breaks a rule of the extensions or does not decode, and a buffer view without the extension in a fallback buffer, whose bytes only the decoded streams give.
class MeshoptDecoder3D final {
  public:
    static void decode(GltfDocument3D& document, ValueMeter3D& meter, const Diagnostics3D& diagnostics);

  private:
    static constexpr std::uint8_t kVertexHeader = 0xA0;
    static constexpr std::uint8_t kVertexHeaderVersion1 = 0xA1;
    static constexpr std::uint8_t kTriangleHeader = 0xE1;
    static constexpr std::uint8_t kIndexHeader = 0xD1;

    MeshoptDecoder3D(GltfDocument3D& target, ValueMeter3D& valueMeter, const Diagnostics3D& documentDiagnostics);

    void decodeView(std::size_t view);
    void validate(const GltfBufferView3D& view, const std::string& owner) const;
    void decodeStream(const GltfBufferView3D::Compression& compression, std::span<std::uint8_t> target, std::span<const std::uint8_t> source, const std::string& owner) const;
    static void applyFilter(const GltfBufferView3D::Compression& compression, std::span<std::uint8_t> target);
    // Tells whether a filter decodes the elements of a stream of a mode and a stride, as the extensions define.
    [[nodiscard]] static bool fitsFilter(GltfBufferView3D::Compression::Filter filter, GltfBufferView3D::Compression::Mode mode, std::uint32_t stride) noexcept;
    // The first byte of a stream, which names its codec and its version.
    [[nodiscard]] static bool isKnownHeader(const GltfBufferView3D::Compression& compression, std::uint8_t header) noexcept;

    GltfDocument3D& document;
    ValueMeter3D& meter;
    const Diagnostics3D& diagnostics;
};

} // namespace haylen::gltf
