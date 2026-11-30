#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"

namespace haylen::animation3d {

// Reads the accessors of a glTF document for the clips, skeletons, skins and morph targets that the document makes, and reports an accessor that the document lacks, of the wrong kind, whose data lies outside its buffers or that gives more values than the reader holds as the `gltf::ReadError` of the file, with the part of the file that `owner` names.
class GltfAccessors3D final {
  public:
    [[nodiscard]] static std::vector<float> readFloats(const gltf::Document& document, std::size_t accessor, const std::string& owner);
    [[nodiscard]] static std::vector<std::uint32_t> readUnsigned(const gltf::Document& document, std::size_t accessor, const std::string& owner);

  private:
    [[noreturn]] static void fail(std::size_t accessor, const std::string& owner);
};

} // namespace haylen::animation3d
