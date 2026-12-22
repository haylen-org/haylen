#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Reads the `.shader` packages that plugins hand the 3D services of the contract as bytes.
class ContractShader3D final {
  public:
    // Returns the shader of the bytes, named in its errors after what it serves, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for bytes that are no shader package of this version of Haylen.
    [[nodiscard]] static graphics::Shader parse(std::span<const std::byte> bytes, std::string_view file);
};

} // namespace haylen::graphics3d
