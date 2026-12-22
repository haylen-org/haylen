#include "platform/PushedFrames.hpp"

#include <cstddef>
#include <cstdint>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

void PushedFrames::checkPixels(std::span<const std::byte> pixels, std::uint32_t width, std::uint32_t height, std::uint32_t stride) {
    const std::size_t row = std::size_t{width} * 4;
    if (width == 0 || height == 0 || stride < row) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A video frame needs a size of at least one pixel and a stride of at least four bytes for each pixel of a row.");
    }

    const std::size_t needed = std::size_t{stride} * (height - 1) + row;
    if (pixels.size() < needed) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The pixels of a video frame end before its last row.");
    }
}

} // namespace haylen::platform
