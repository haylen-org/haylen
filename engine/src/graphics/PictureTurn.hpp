#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::graphics {

// Turns the pictures of a video upright, which a file of a phone stores as its sensor stood: a picture mirrors left to right where its reader says so and then turns clockwise by the quarter turns of its reader, on the worker that takes the picture from the reader.
class PictureTurn final {
  public:
    // The info of a reader with the size of the upright picture, whose sides change places in a quarter turn.
    [[nodiscard]] static platform::VideoReaderClient::Info makeUpright(platform::VideoReaderClient::Info info) noexcept;

    // Writes a picture of the reader upright into the frame with its size, reusing its storage. Throws `std::invalid_argument` for pixels that are not the size of the picture.
    static void write(const platform::VideoReaderClient::Info& info, const platform::VideoReaderClient::Frame& picture, ExternalTexture::Frame& frame);

  private:
    static constexpr std::size_t kPixelSize = 4;

    // The side of the squares that turn one after another, whose rows and columns both stay in the cache.
    static constexpr std::ptrdiff_t kTile = 32;

    [[nodiscard]] static int getQuarterTurns(const platform::VideoReaderClient::Info& info) noexcept;

    // Where the stored picture holds the pixel of a column and a row of the upright one, counted in pixels from its start.
    [[nodiscard]] static std::ptrdiff_t locate(const platform::VideoReaderClient::Info& info, const platform::VideoReaderClient::Frame& picture, std::ptrdiff_t column, std::ptrdiff_t row) noexcept;
};

} // namespace haylen::graphics
