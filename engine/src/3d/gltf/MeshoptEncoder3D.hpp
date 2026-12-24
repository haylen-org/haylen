#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfBufferView3D.hpp"

namespace haylen::gltf {

// Compresses the bytes of buffer views into the streams of `KHR_meshopt_compression` that `MeshoptDecoder3D` decodes, each with the codec of its mode.
class MeshoptEncoder3D final {
  public:
    using Mode = GltfBufferView3D::Compression::Mode;

    static constexpr std::string_view kExtension = "KHR_meshopt_compression";

    MeshoptEncoder3D() = delete;

    // Whether the codec of a mode takes elements of a stride: strides of four bytes up to 256 for attributes, whole triangles of indices of 16 or 32 bits, and any count of such indices in their exact order.
    [[nodiscard]] static bool accepts(Mode mode, std::uint64_t count, std::uint32_t stride) noexcept;

    // The stream of elements that the codec accepts. The codec of triangles may turn the corners of each one, which keeps the side that it faces.
    [[nodiscard]] static std::vector<std::uint8_t> encode(Mode mode, std::span<const std::uint8_t> bytes, std::uint32_t stride);

  private:
    static constexpr std::uint32_t kMaxStride = 256;

    [[nodiscard]] static std::vector<std::uint32_t> readIndices(std::span<const std::uint8_t> bytes, std::uint32_t stride);
};

} // namespace haylen::gltf
