#include "graphics/PictureTurn.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace haylen::graphics {

using Info = platform::VideoReaderClient::Info;

Info PictureTurn::makeUpright(Info info) noexcept {
    if (getQuarterTurns(info) % 2 != 0) {
        std::swap(info.width, info.height);
    }

    return info;
}

// A reader of a plugin may hold any number, of which only the part within one turn counts.
int PictureTurn::getQuarterTurns(const Info& info) noexcept {
    return static_cast<int>(info.turn) & 3;
}

void PictureTurn::write(const Info& info, const platform::VideoReaderClient::Frame& picture, ExternalTexture::Frame& frame) {
    if (picture.width <= 0 || picture.height <= 0 || picture.pixels.size() != static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height) * kPixelSize) {
        throw std::invalid_argument("The decoder of the video gave a picture whose pixels are not its width by its height in RGBA8.");
    }

    const int quarterTurns = getQuarterTurns(info);
    const bool sideways = quarterTurns % 2 != 0;
    frame.width = sideways ? picture.height : picture.width;
    frame.height = sideways ? picture.width : picture.height;
    frame.pixels.resize(picture.pixels.size());
    if (quarterTurns == 0 && !info.mirrored) {
        std::memcpy(frame.pixels.data(), picture.pixels.data(), picture.pixels.size());
        return;
    }

    // One step along a row and one step down the upright picture each move by a fixed number of stored pixels.
    const std::ptrdiff_t start = locate(info, picture, 0, 0);
    const std::ptrdiff_t alongRow = locate(info, picture, 1, 0) - start;
    const std::ptrdiff_t downColumn = locate(info, picture, 0, 1) - start;
    const std::ptrdiff_t width = frame.width;
    const std::ptrdiff_t height = frame.height;
    const auto pixelSize = static_cast<std::ptrdiff_t>(kPixelSize);

    for (std::ptrdiff_t top = 0; top < height; top += kTile) {
        for (std::ptrdiff_t left = 0; left < width; left += kTile) {
            const std::ptrdiff_t right = std::min(left + kTile, width);
            for (std::ptrdiff_t row = top; row < std::min(top + kTile, height); ++row) {
                std::uint8_t* target = frame.pixels.data() + (row * width + left) * pixelSize;
                std::ptrdiff_t source = start + row * downColumn + left * alongRow;
                for (std::ptrdiff_t column = left; column < right; ++column, source += alongRow, target += pixelSize) {
                    std::memcpy(target, picture.pixels.data() + source * pixelSize, kPixelSize);
                }
            }
        }
    }
}

std::ptrdiff_t PictureTurn::locate(const Info& info, const platform::VideoReaderClient::Frame& picture, std::ptrdiff_t column, std::ptrdiff_t row) noexcept {
    const std::ptrdiff_t lastColumn = picture.width - 1;
    const std::ptrdiff_t lastRow = picture.height - 1;
    std::ptrdiff_t storedColumn = column;
    std::ptrdiff_t storedRow = row;
    switch (getQuarterTurns(info)) {
    case 1:
        storedColumn = row;
        storedRow = lastRow - column;
        break;
    case 2:
        storedColumn = lastColumn - column;
        storedRow = lastRow - row;
        break;
    case 3:
        storedColumn = lastColumn - row;
        storedRow = column;
        break;
    default:
        break;
    }

    if (info.mirrored) {
        storedColumn = lastColumn - storedColumn;
    }

    return storedRow * picture.width + storedColumn;
}

} // namespace haylen::graphics
