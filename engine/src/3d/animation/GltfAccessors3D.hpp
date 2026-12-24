#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"

namespace haylen::animation3d {

// Reads the accessors of a glTF document for the clips, skeletons, skins and morph targets that the document makes, and reports an accessor that the document lacks or of the wrong kind as the `gltf::GltfReadError3D` of the file, with the part of the file that `owner` names, while `gltf::AccessorReader3D` reports the rest of what an accessor does wrong.
class GltfAccessors3D final {
  public:
    [[nodiscard]] static std::vector<float> readFloats(const gltf::GltfDocument3D& document, std::size_t accessor, const std::string& owner);
    [[nodiscard]] static std::vector<std::uint32_t> readUnsigned(const gltf::GltfDocument3D& document, std::size_t accessor, const std::string& owner);

  private:
    [[noreturn]] static void fail(std::size_t accessor, const std::string& owner);
};

} // namespace haylen::animation3d
