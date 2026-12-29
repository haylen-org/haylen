#include "haylen/graphics/Image.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <limits>
#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "graphics/PixelMemory.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "webp/decode.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_FAILURE_USERMSG
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_TGA
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_MALLOC(size) haylen::graphics::PixelMemory::allocate(size)
#define STBI_REALLOC_SIZED(block, oldSize, newSize) haylen::graphics::PixelMemory::reallocate(block, oldSize, newSize)
#define STBI_FREE(block) haylen::graphics::PixelMemory::release(block)
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

namespace haylen::graphics {

Image::Pixels::Pixels(std::vector<std::uint8_t> bytes) noexcept : owned(std::move(bytes)) {}

Image::Pixels::Pixels(std::uint8_t* bytes, std::size_t size) noexcept : adopted(bytes), adoptedSize(size) {}

Image::Pixels::Pixels(const Pixels& other) : owned(other.data(), other.data() + other.size()) {}

Image::Pixels& Image::Pixels::operator=(const Pixels& other) {
    if (this != &other) {
        *this = Pixels(other);
    }

    return *this;
}

void Image::Pixels::Release::operator()(std::uint8_t* bytes) const noexcept {
    PixelMemory::release(bytes);
}

std::size_t Image::byteCount(int columns, int rows) {
    if (columns < 0 || rows < 0) {
        throw std::invalid_argument("Image dimensions cannot be negative.");
    }

    if (columns > kMaxSide || rows > kMaxSide) {
        throw std::invalid_argument("The image of " + std::to_string(columns) + " by " + std::to_string(rows) + " pixels is too large. An image has at most " + std::to_string(kMaxSide) + " pixels on a side.");
    }

    return static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows) * 4U;
}

Image::Image(int imageWidth, int imageHeight, math::Color fill) : width(imageWidth), height(imageHeight), pixels(std::vector<std::uint8_t>(byteCount(imageWidth, imageHeight))) {
    const std::uint32_t packed = fill.toRgba8();
    for (std::size_t offset = 0; offset < pixels.size(); offset += 4) {
        pixels[offset + 0] = static_cast<std::uint8_t>(packed & 0xFFU);
        pixels[offset + 1] = static_cast<std::uint8_t>((packed >> 8U) & 0xFFU);
        pixels[offset + 2] = static_cast<std::uint8_t>((packed >> 16U) & 0xFFU);
        pixels[offset + 3] = static_cast<std::uint8_t>((packed >> 24U) & 0xFFU);
    }
}

Image::Image(int imageWidth, int imageHeight, std::vector<std::uint8_t> data) : width(imageWidth), height(imageHeight), pixels(std::move(data)) {
    checkByteCount(imageWidth, imageHeight, pixels.size());
}

Image::Image(int imageWidth, int imageHeight, Pixels data) noexcept : width(imageWidth), height(imageHeight), pixels(std::move(data)) {}

// The decoder allocates through the pixel memory, capped at the largest buffer an image of the size its header declares needs: the compressed data it gathers in a buffer that doubles as it grows, and the rows of four 16-bit channels with a filter byte each. A stream that inflates past its image therefore fails instead of growing a buffer without end.
Image Image::decode(std::span<const std::uint8_t> encoded, int maxSide, std::string_view file) {
    if (maxSide < 1 || maxSide > kMaxSide) {
        throw std::invalid_argument("The largest side of a decoded image is from 1 to " + std::to_string(kMaxSide) + " pixels.");
    }

    if (hasSignature(encoded, 0, "RIFF") && hasSignature(encoded, 8, "WEBP")) {
        return decodeWebp(encoded, maxSide, file);
    }

    const Area area = measure(encoded, file);
    int columns = area.width;
    int rows = area.height;
    int channels = 0;
    if (columns > maxSide || rows > maxSide) {
        throw std::runtime_error(describe(file) + " of " + std::to_string(columns) + " by " + std::to_string(rows) + " pixels is too large to decode. The image may have at most " + std::to_string(maxSide) + " pixels on a side.");
    }

    const int size = static_cast<int>(encoded.size());
    const PixelMemory::Cap cap(encoded.size() * 2U + static_cast<std::size_t>(rows) * (1U + static_cast<std::size_t>(columns) * 8U) + kDecodeSlack);
    stbi_uc* decoded = stbi_load_from_memory(encoded.data(), size, &columns, &rows, &channels, STBI_rgb_alpha);
    if (decoded == nullptr && cap.hasRefused()) {
        throw std::runtime_error(describe(file) + " could not be decoded, because its data holds more than an image of " + std::to_string(columns) + " by " + std::to_string(rows) + " pixels.");
    }

    if (decoded == nullptr) {
        throw std::runtime_error(describe(file) + " is damaged, or it is not a PNG, JPEG, WebP, TGA, BMP or GIF file.");
    }

    return {columns, rows, Pixels(decoded, static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows) * 4U)};
}

// A WebP file tells its size and whether it is animated before any pixel decodes, and its pixels decode straight into the buffer that the image keeps.
Image Image::decodeWebp(std::span<const std::uint8_t> encoded, int maxSide, std::string_view file) {
    // A file cut short still tells the size its header declares, which is checked before the file fails as damaged.
    WebPBitstreamFeatures features{};
    const VP8StatusCode status = WebPGetFeatures(encoded.data(), encoded.size(), &features);
    const bool complete = status == VP8_STATUS_OK;
    if (!complete && (status != VP8_STATUS_NOT_ENOUGH_DATA || features.width < 1 || features.height < 1)) {
        throw std::runtime_error(describe(file) + " is damaged, or it is not a PNG, JPEG, WebP, TGA, BMP or GIF file.");
    }

    if (features.has_animation != 0) {
        throw std::runtime_error(describe(file) + " is an animated WebP image, while Haylen decodes still images. Save it as a still image, or play its frames as a sprite sheet.");
    }

    const int columns = features.width;
    const int rows = features.height;
    if (columns < 1 || rows < 1) {
        throw std::runtime_error(describe(file) + " of " + std::to_string(columns) + " by " + std::to_string(rows) + " pixels has no pixels to decode.");
    }

    if (columns > maxSide || rows > maxSide) {
        throw std::runtime_error(describe(file) + " of " + std::to_string(columns) + " by " + std::to_string(rows) + " pixels is too large to decode. The image may have at most " + std::to_string(maxSide) + " pixels on a side.");
    }

    if (!complete) {
        throw std::runtime_error(describe(file) + " is damaged, or it is not a PNG, JPEG, WebP, TGA, BMP or GIF file.");
    }

    const std::size_t bytes = byteCount(columns, rows);
    auto* buffer = static_cast<std::uint8_t*>(PixelMemory::allocate(bytes));
    if (buffer == nullptr) {
        throw std::bad_alloc();
    }

    Pixels pixels(buffer, bytes);
    if (WebPDecodeRGBAInto(encoded.data(), encoded.size(), buffer, bytes, columns * 4) == nullptr) {
        throw std::runtime_error(describe(file) + " is damaged, or it is not a PNG, JPEG, WebP, TGA, BMP or GIF file.");
    }

    return {columns, rows, std::move(pixels)};
}

bool Image::recognizes(std::span<const std::uint8_t> encoded) noexcept {
    if (hasSignature(encoded, 0, "RIFF") && hasSignature(encoded, 8, "WEBP")) {
        return true;
    }

    int columns = 0;
    int rows = 0;
    int channels = 0;
    return encoded.size() <= static_cast<std::size_t>(std::numeric_limits<int>::max()) && stbi_info_from_memory(encoded.data(), static_cast<int>(encoded.size()), &columns, &rows, &channels) != 0;
}

// A WebP file cut short still tells the size its header declares, which the decode checks before the file fails as damaged.
Image::Area Image::measure(std::span<const std::uint8_t> encoded, std::string_view file) {
    if (encoded.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw std::runtime_error(describe(file) + " of " + std::to_string(encoded.size()) + " bytes is too large to decode. An encoded image holds at most " + std::to_string(std::numeric_limits<int>::max()) + " bytes.");
    }

    int columns = 0;
    int rows = 0;
    if (hasSignature(encoded, 0, "RIFF") && hasSignature(encoded, 8, "WEBP")) {
        WebPBitstreamFeatures features{};
        const VP8StatusCode status = WebPGetFeatures(encoded.data(), encoded.size(), &features);
        if (status != VP8_STATUS_OK && (status != VP8_STATUS_NOT_ENOUGH_DATA || features.width < 1 || features.height < 1)) {
            throw std::runtime_error(describe(file) + " is damaged, or it is not a PNG, JPEG, WebP, TGA, BMP or GIF file.");
        }

        columns = features.width;
        rows = features.height;
    } else {
        int channels = 0;
        if (stbi_info_from_memory(encoded.data(), static_cast<int>(encoded.size()), &columns, &rows, &channels) == 0) {
            throw std::runtime_error(describe(file) + " is damaged, or it is not a PNG, JPEG, WebP, TGA, BMP or GIF file.");
        }
    }

    if (columns < 1 || rows < 1) {
        throw std::runtime_error(describe(file) + " of " + std::to_string(columns) + " by " + std::to_string(rows) + " pixels has no pixels to decode.");
    }

    return {0, 0, columns, rows};
}

bool Image::hasSignature(std::span<const std::uint8_t> bytes, std::size_t offset, std::string_view signature) noexcept {
    if (bytes.size() < offset + signature.size()) {
        return false;
    }

    for (std::size_t index = 0; index < signature.size(); ++index) {
        if (bytes[offset + index] != static_cast<std::uint8_t>(signature[index])) {
            return false;
        }
    }

    return true;
}

std::vector<std::uint8_t> Image::encodePng() const {
    if (pixels.empty()) {
        throw std::invalid_argument("An empty image has no PNG file.");
    }

    FileOutput output;
    const int written = stbi_write_png_to_func(&appendFile, &output, width, height, 4, pixels.data(), width * 4);
    if (written == 0 || output.bytes.size() != output.requested) {
        throw std::bad_alloc();
    }

    return std::move(output.bytes);
}

std::vector<std::uint8_t> Image::encodeJpeg(int quality) const {
    checkJpegQuality(quality);
    if (pixels.empty()) {
        throw std::invalid_argument("An empty image has no JPEG file.");
    }

    FileOutput output;
    const int written = stbi_write_jpg_to_func(&appendFile, &output, width, height, 4, pixels.data(), quality);
    if (written == 0 || output.bytes.size() != output.requested) {
        throw std::bad_alloc();
    }

    return std::move(output.bytes);
}

void Image::checkJpegQuality(int quality) {
    if (quality < 1 || quality > kBestJpegQuality) {
        throw std::invalid_argument(std::format("The quality of a JPEG file goes from 1 to {}, and {} is outside it.", kBestJpegQuality, quality));
    }
}

void Image::appendFile(void* context, void* data, int size) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        auto& output = *static_cast<FileOutput*>(context);
        output.requested += static_cast<std::size_t>(size);
        output.bytes.insert(output.bytes.end(), static_cast<const std::uint8_t*>(data), static_cast<const std::uint8_t*>(data) + size);
    });
    // clang-format on
}

// Colors are divided by their alpha once the image checked that the data fills it.
Image Image::fromRendered(std::vector<std::uint8_t> data, int columns, int rows) {
    Image image(columns, rows, std::move(data));
    const std::span<std::uint8_t> pixels = image.getWritablePixels();
    for (std::size_t offset = 0; offset < pixels.size(); offset += 4) {
        const unsigned alpha = pixels[offset + 3];
        if (alpha == 0U || alpha == 255U) {
            continue;
        }

        for (std::size_t channel = 0; channel < 3; ++channel) {
            pixels[offset + channel] = static_cast<std::uint8_t>(std::min(255U, (static_cast<unsigned>(pixels[offset + channel]) * 255U + alpha / 2U) / alpha));
        }
    }

    return image;
}

std::string Image::describe(std::string_view file) {
    return file.empty() ? std::string("The image") : "The image \"" + std::string(file) + "\"";
}

// The far edges add up in 64 bits, so an area that reaches past the largest int clips instead of wrapping around.
Image::Area Image::clip(const Area& area, int columns, int rows) noexcept {
    const int left = std::max(area.x, 0);
    const int top = std::max(area.y, 0);
    const auto right = static_cast<int>(std::min<std::int64_t>(std::int64_t{area.x} + area.width, columns));
    const auto bottom = static_cast<int>(std::min<std::int64_t>(std::int64_t{area.y} + area.height, rows));
    return {left, top, std::max(right - left, 0), std::max(bottom - top, 0)};
}

void Image::fill(const Area& area, math::Color color) noexcept {
    const Area inside = clip(area, width, height);
    const std::uint32_t packed = color.toRgba8();
    for (int row = inside.y; row < inside.y + inside.height; ++row) {
        for (int column = inside.x; column < inside.x + inside.width; ++column) {
            std::memcpy(&pixels[static_cast<std::size_t>(row * width + column) * 4U], &packed, 4);
        }
    }

    mipmaps.clear();
}

// The copy is clipped to the source area inside the source and to the destination inside this image, and blending mixes straight colors by the alpha of the source over the alpha of the destination.
void Image::blit(const Image& source, const Area& from, int x, int y, BlitMode mode) {
    if (&source == this) {
        const Image snapshot = *this;
        blit(snapshot, from, x, y, mode);
        return;
    }

    // The place of the copy reckons in 64 bits, so no position or source area wraps around, and a copy that lands wholly outside this image draws nothing.
    const Area region = clip(from, source.width, source.height);
    const std::int64_t placedX = std::int64_t{x} + region.x - from.x;
    const std::int64_t placedY = std::int64_t{y} + region.y - from.y;
    if (placedX >= width || placedY >= height || placedX + region.width <= 0 || placedY + region.height <= 0) {
        return;
    }

    const auto shiftX = static_cast<int>(placedX);
    const auto shiftY = static_cast<int>(placedY);
    const Area target = clip({shiftX, shiftY, region.width, region.height}, width, height);
    for (int row = 0; row < target.height; ++row) {
        const int sourceRow = region.y + (target.y - shiftY) + row;
        const int sourceColumn = region.x + (target.x - shiftX);
        const std::uint8_t* in = &source.pixels[static_cast<std::size_t>(sourceRow * source.width + sourceColumn) * 4U];
        std::uint8_t* out = &pixels[static_cast<std::size_t>((target.y + row) * width + target.x) * 4U];
        if (mode == BlitMode::Replace) {
            std::memcpy(out, in, static_cast<std::size_t>(target.width) * 4U);
            continue;
        }

        for (int column = 0; column < target.width; ++column, in += 4, out += 4) {
            const float alpha = static_cast<float>(in[3]) / 255.0F;
            const float below = static_cast<float>(out[3]) / 255.0F * (1.0F - alpha);
            const float total = alpha + below;
            for (int channel = 0; channel < 3; ++channel) {
                out[channel] = total > 0.0F ? static_cast<std::uint8_t>(std::lround((static_cast<float>(in[channel]) * alpha + static_cast<float>(out[channel]) * below) / total)) : in[channel];
            }

            out[3] = static_cast<std::uint8_t>(std::lround(total * 255.0F));
        }
    }

    mipmaps.clear();
}

Image Image::crop(const Area& area) const {
    checkInside(area);
    Image result(area.width, area.height);
    result.blit(*this, area, 0, 0);
    return result;
}

void Image::readPixels(const Area& area, std::span<std::uint8_t> target) const {
    checkInside(area);
    checkByteCount(area.width, area.height, target.size());
    const auto rowBytes = static_cast<std::size_t>(area.width) * 4;
    const std::size_t stride = static_cast<std::size_t>(width) * 4;
    for (int row = 0; row < area.height; ++row) {
        const std::size_t offset = static_cast<std::size_t>(area.y + row) * stride + static_cast<std::size_t>(area.x) * 4;
        std::copy_n(pixels.data() + offset, rowBytes, target.subspan(static_cast<std::size_t>(row) * rowBytes, rowBytes).begin());
    }
}

void Image::writePixels(const Area& area, std::span<const std::uint8_t> source) {
    checkInside(area);
    checkByteCount(area.width, area.height, source.size());
    const auto rowBytes = static_cast<std::size_t>(area.width) * 4;
    const std::span<std::uint8_t> written = getWritablePixels();
    const std::size_t stride = static_cast<std::size_t>(width) * 4;
    for (int row = 0; row < area.height; ++row) {
        const std::size_t offset = static_cast<std::size_t>(area.y + row) * stride + static_cast<std::size_t>(area.x) * 4;
        std::copy_n(source.subspan(static_cast<std::size_t>(row) * rowBytes, rowBytes).begin(), rowBytes, written.subspan(offset, rowBytes).begin());
    }
}

void Image::checkInside(const Area& area) const {
    if (area.x < 0 || area.y < 0 || area.width < 0 || area.height < 0 || area.x > width || area.y > height || area.width > width - area.x || area.height > height - area.y) {
        throw std::out_of_range("The area " + std::to_string(area.x) + ", " + std::to_string(area.y) + ", " + std::to_string(area.width) + " by " + std::to_string(area.height) + " is not inside the image of " + std::to_string(width) + " by " + std::to_string(height) + " pixels.");
    }
}

void Image::checkByteCount(int columns, int rows, std::size_t count) {
    const std::size_t expected = byteCount(columns, rows);
    if (count != expected) {
        throw std::invalid_argument("The pixels of " + std::to_string(columns) + " by " + std::to_string(rows) + " are " + std::to_string(expected) + " bytes, four for each pixel, but " + std::to_string(count) + " were given.");
    }
}

void Image::extrude(const Area& area, int amount) noexcept {
    const Area inside = clip(area, width, height);
    if (inside.width == 0 || inside.height == 0 || amount <= 0) {
        return;
    }

    const Area grown = clip({inside.x - amount, inside.y - amount, inside.width + amount * 2, inside.height + amount * 2}, width, height);
    for (int row = grown.y; row < grown.y + grown.height; ++row) {
        const int sourceRow = std::clamp(row, inside.y, inside.y + inside.height - 1);
        for (int column = grown.x; column < grown.x + grown.width; ++column) {
            const int sourceColumn = std::clamp(column, inside.x, inside.x + inside.width - 1);
            if (sourceRow != row || sourceColumn != column) {
                std::memcpy(&pixels[static_cast<std::size_t>(row * width + column) * 4U], &pixels[static_cast<std::size_t>(sourceRow * width + sourceColumn) * 4U], 4);
            }
        }
    }

    mipmaps.clear();
}

// A search from every pixel that shows at once reaches each transparent pixel first from the nearest one, which lends it its color, one ring of pixels at a time. Only the pixels that touch a transparent one start it, so an opaque image, such as a photo, costs one look at its alpha and no memory.
void Image::bleed() {
    mipmaps.clear();
    if (!hasTransparentPixels()) {
        return;
    }

    std::vector<std::uint8_t> reached(pixels.size() / 4U);
    for (std::size_t index = 0; index < reached.size(); ++index) {
        reached[index] = pixels[index * 4U + 3U] > 0 ? 1 : 0;
    }

    std::vector<std::uint32_t> queue = findEdges(reached);
    std::size_t ringEnd = queue.size();
    int ring = 0;
    for (std::size_t head = 0; head < queue.size(); ++head) {
        if (head == ringEnd) {
            ringEnd = queue.size();

            if (++ring == kBleedReach) {
                break;
            }
        }

        const std::uint32_t index = queue[head];
        const int x = static_cast<int>(index % static_cast<std::uint32_t>(width));
        const int y = static_cast<int>(index / static_cast<std::uint32_t>(width));
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = x + dx;
                const int ny = y + dy;
                if (nx < 0 || ny < 0 || nx >= width || ny >= height) {
                    continue;
                }

                const auto next = static_cast<std::size_t>(ny * width + nx);
                if (reached[next] != 0) {
                    continue;
                }

                reached[next] = 1;
                std::memcpy(&pixels[next * 4U], &pixels[static_cast<std::size_t>(index) * 4U], 3);
                queue.push_back(static_cast<std::uint32_t>(next));
            }
        }
    }
}

bool Image::hasTransparentPixels() const noexcept {
    for (std::size_t index = 3; index < pixels.size(); index += 4) {
        if (pixels[index] == 0) {
            return true;
        }
    }

    return false;
}

// Each column of the three rows around a row tells once whether it holds a transparent pixel, so a pixel looks at three columns instead of its eight neighbors.
std::vector<std::uint32_t> Image::findEdges(std::span<const std::uint8_t> shows) const {
    const auto columns = static_cast<std::size_t>(width);
    const auto rows = static_cast<std::size_t>(height);
    std::vector<std::uint32_t> edges;
    std::vector<std::uint8_t> open(columns + 2U);
    for (std::size_t row = 0; row < rows; ++row) {
        const std::span<const std::uint8_t> here = shows.subspan(row * columns, columns);
        const std::span<const std::uint8_t> above = row > 0 ? shows.subspan((row - 1U) * columns, columns) : here;
        const std::span<const std::uint8_t> below = row + 1U < rows ? shows.subspan((row + 1U) * columns, columns) : here;
        for (std::size_t column = 0; column < columns; ++column) {
            open[column + 1U] = static_cast<std::uint8_t>((above[column] & here[column] & below[column]) ^ 1U);
        }

        for (std::size_t column = 0; column < columns; ++column) {
            if (here[column] != 0 && (open[column] | open[column + 1U] | open[column + 2U]) != 0) {
                edges.push_back(static_cast<std::uint32_t>(row * columns + column));
            }
        }
    }

    return edges;
}

Image::Area Image::getVisibleArea() const noexcept {
    int left = width;
    int top = height;
    int right = -1;
    int bottom = -1;
    for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
            if (pixels[static_cast<std::size_t>(row * width + column) * 4U + 3U] > 0) {
                left = std::min(left, column);
                right = std::max(right, column);
                top = std::min(top, row);
                bottom = std::max(bottom, row);
            }
        }
    }

    return right < 0 ? Area{} : Area{left, top, right - left + 1, bottom - top + 1};
}

bool Image::isOpaque() const noexcept {
    const std::span<const std::uint8_t> bytes = getPixels();
    for (std::size_t index = 3; index < bytes.size(); index += 4) {
        if (bytes[index] != 255) {
            return false;
        }
    }

    return !bytes.empty();
}

Image Image::halved() const {
    const int halfWidth = std::max(1, width / 2);
    const int halfHeight = std::max(1, height / 2);
    Image result(halfWidth, halfHeight);
    for (int row = 0; row < halfHeight; ++row) {
        for (int column = 0; column < halfWidth; ++column) {
            std::array<float, 3> weighted{};
            std::array<float, 3> plain{};
            float alpha = 0.0F;
            for (int dy = 0; dy < 2; ++dy) {
                for (int dx = 0; dx < 2; ++dx) {
                    const int x = std::min(column * 2 + dx, width - 1);
                    const int y = std::min(row * 2 + dy, height - 1);
                    const std::uint8_t* in = &pixels[static_cast<std::size_t>(y * width + x) * 4U];
                    const float weight = static_cast<float>(in[3]);
                    for (std::size_t channel = 0; channel < 3; ++channel) {
                        weighted[channel] += static_cast<float>(in[channel]) * weight;
                        plain[channel] += static_cast<float>(in[channel]);
                    }

                    alpha += weight;
                }
            }

            std::uint8_t* out = &result.pixels[static_cast<std::size_t>(row * halfWidth + column) * 4U];
            for (std::size_t channel = 0; channel < 3; ++channel) {
                out[channel] = static_cast<std::uint8_t>(std::lround(alpha > 0.0F ? weighted[channel] / alpha : plain[channel] / 4.0F));
            }

            out[3] = static_cast<std::uint8_t>(std::lround(alpha / 4.0F));
        }
    }

    return result;
}

void Image::buildMipmaps() {
    mipmaps.clear();
    std::size_t levels = 0;
    for (int size = std::max(width, height); size > 1; size /= 2) {
        ++levels;
    }

    mipmaps.reserve(levels);
    for (std::size_t level = 0; level < levels; ++level) {
        mipmaps.push_back(level == 0 ? halved() : mipmaps.back().halved());
    }
}

math::Color Image::getPixel(int x, int y) const noexcept {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return math::Color::transparent();
    }

    const auto offset = static_cast<std::size_t>((y * width + x) * 4);
    return math::Color::fromRgba8(pixels[offset], pixels[offset + 1], pixels[offset + 2], pixels[offset + 3]);
}

void Image::setPixel(int x, int y, math::Color color) noexcept {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return;
    }

    mipmaps.clear();
    const auto offset = static_cast<std::size_t>((y * width + x) * 4);
    const std::uint32_t packed = color.toRgba8();
    pixels[offset + 0] = static_cast<std::uint8_t>(packed & 0xFFU);
    pixels[offset + 1] = static_cast<std::uint8_t>((packed >> 8U) & 0xFFU);
    pixels[offset + 2] = static_cast<std::uint8_t>((packed >> 16U) & 0xFFU);
    pixels[offset + 3] = static_cast<std::uint8_t>((packed >> 24U) & 0xFFU);
}

} // namespace haylen::graphics
