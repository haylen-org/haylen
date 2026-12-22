#include "3d/graphics/ContractShader3D.hpp"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::graphics3d {

graphics::Shader ContractShader3D::parse(std::span<const std::byte> bytes, std::string_view file) {
    std::vector<std::uint8_t> copied(bytes.size());
    std::ranges::transform(bytes, copied.begin(), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    try {
        return graphics::Shader::parse(std::move(copied), file);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

} // namespace haylen::graphics3d
