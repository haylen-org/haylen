#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Writes glTF 2.0 files in their binary form. A `GltfDocument3D` that the reader made, or that an app changed or built by the same rules, becomes one GLB file: its buffers, images and light profiles lie in the binary chunk, wherever they came from, its videos and sounds that lie in files of their own stay there under their URIs, the shaders that a build made for its materials stay out, and the meshes and streams that the file compresses stay compressed, so reading the file beside those files gives the same document again.
class GltfWriter3D final {
  public:
    GltfWriter3D() = delete;

    // The bytes of the GLB file of a document whose resources are loaded. It leaves out animations without channels, which the format does not take, and never checks the rules of glTF, which the reader does. Throws `std::invalid_argument` for a document whose buffer views reach past their buffers or that holds a text that is not valid UTF-8 or a number that is not finite, and `std::length_error` for a file longer than the format allows.
    [[nodiscard]] static std::vector<std::uint8_t> write(const GltfDocument3D& document);

    // Packs the JSON of a glTF file and the bytes of its first buffer, which may be none, as a GLB file, with the JSON padded by spaces and the binary chunk by zeros. Throws `std::invalid_argument` for JSON with a text that is not valid UTF-8 or a number that is not finite, and `std::length_error` for a file longer than the format allows.
    [[nodiscard]] static std::vector<std::uint8_t> pack(const core::Json& json, std::span<const std::uint8_t> binary);

  private:
    static void appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value);
};

} // namespace haylen::gltf
