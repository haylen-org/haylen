#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics {

// CPU-side RGBA8 pixels, usually decoded on a worker thread before becoming a texture.
class Image final {
  public:
    // A rectangle of whole pixels.
    struct Area {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;

        [[nodiscard]] constexpr bool operator==(const Area&) const noexcept = default;
    };

    // Whether a blit replaces the pixels it covers or blends its pixels over them by their alpha.
    enum class BlitMode : std::uint8_t {
        Replace,
        Blend,
    };

    // The longest side of an image in pixels, which keeps every image within a size that memory and the pixel arithmetic of 32 bits hold.
    static constexpr int kMaxSide = 16384;

    // The best quality of a JPEG file, and the one that keeps a photo without visible blocks at a fraction of its PNG file.
    static constexpr int kBestJpegQuality = 100;
    static constexpr int kDefaultJpegQuality = 90;

    Image() = default;
    Image(int imageWidth, int imageHeight, math::Color fill = math::Color::transparent());
    Image(int imageWidth, int imageHeight, std::vector<std::uint8_t> data);

    // Decodes PNG, JPEG, WebP, TGA, BMP and GIF data into the buffer the decoder fills, still WebP images lossy, lossless or with alpha, as the decoder of the engine that `ImageDecoders` holds does, checking the size its header declares before it allocates a pixel, so data from anywhere, such as a downloaded picture, can name the longest side it accepts. Throws `std::runtime_error` when the data is not a supported image or declares an image with a side longer than the largest side, with the name of the file in the message when the data comes from one, and `std::invalid_argument` for a largest side under 1 or above `kMaxSide`.
    [[nodiscard]] static Image decode(std::span<const std::uint8_t> encoded, int maxSide = kMaxSide, std::string_view file = {});

    // Tells from the header whether the data is a PNG, JPEG, WebP, TGA, BMP or GIF file that `decode` reads.
    [[nodiscard]] static bool recognizes(std::span<const std::uint8_t> encoded) noexcept;

    // Reads the size that the header of a PNG, JPEG, WebP, TGA, BMP or GIF file declares, without decoding a pixel. Throws `std::runtime_error` as `decode` does for data that is not such a file, with the name of the file in the message when the data comes from one.
    [[nodiscard]] static Area measure(std::span<const std::uint8_t> encoded, std::string_view file = {});

    // The subject of the failures of a decode, such as `The image "ui/icon.png"`, or `The image` for data that comes from no file.
    [[nodiscard]] static std::string describe(std::string_view file);

    // Tells whether the bytes of a file hold a signature at an offset, such as `RIFF` at the start of a WebP file.
    [[nodiscard]] static bool hasSignature(std::span<const std::uint8_t> bytes, std::size_t offset, std::string_view signature) noexcept;

    // Turns the pixels a render target holds, premultiplied by alpha with the top row first, into an image of straight colors.
    [[nodiscard]] static Image fromRendered(std::vector<std::uint8_t> data, int columns, int rows);

    // Encodes the image as a PNG file.
    [[nodiscard]] std::vector<std::uint8_t> encodePng() const;

    // Encodes the image as a JPEG file of a quality from 1, the smallest file, to `kBestJpegQuality`. A JPEG file has no alpha, so every pixel keeps its color alone. Throws `std::invalid_argument` as `checkJpegQuality` does and for an empty image.
    [[nodiscard]] std::vector<std::uint8_t> encodeJpeg(int quality = kDefaultJpegQuality) const;

    // Throws `std::invalid_argument` for a quality that a JPEG file does not take.
    static void checkJpegQuality(int quality);

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return pixels.empty();
    }
    [[nodiscard]] std::span<const std::uint8_t> getPixels() const noexcept {
        return {pixels.data(), pixels.size()};
    }

    // Returns the pixels to change in place, which drops the mipmaps made from them.
    [[nodiscard]] std::span<std::uint8_t> getWritablePixels() noexcept {
        mipmaps.clear();
        return {pixels.data(), pixels.size()};
    }

    [[nodiscard]] math::Color getPixel(int x, int y) const noexcept;
    void setPixel(int x, int y, math::Color color) noexcept;

    [[nodiscard]] Area getArea() const noexcept {
        return {0, 0, width, height};
    }

    // Fills the part of the area inside the image with the color.
    void fill(const Area& area, math::Color color) noexcept;

    // Copies the area of the source to the position, clipped to both images, replacing the pixels it covers or blending over them. A source that is this image copies from a snapshot of it.
    void blit(const Image& source, const Area& from, int x, int y, BlitMode mode = BlitMode::Replace);

    // Returns a copy of an area. Throws `std::out_of_range` for an area that is not inside the image.
    [[nodiscard]] Image crop(const Area& area) const;

    // Copies the RGBA bytes of an area into the target, or the source into the area, row after row from the top, in one pass. Throws `std::out_of_range` for an area that is not inside the image and `std::invalid_argument` for bytes that are not four for each pixel of the area.
    void readPixels(const Area& area, std::span<std::uint8_t> target) const;
    void writePixels(const Area& area, std::span<const std::uint8_t> source);

    // Repeats the edge pixels of the area outward by the amount on every side, inside the image, so filtered sampling at the edges of the area reads its own colors.
    void extrude(const Area& area, int amount) noexcept;

    // Gives the fully transparent pixels up to `kBleedReach` pixels around what shows the color of the nearest pixel that shows, keeping their alpha at zero, so linear filtering never pulls a dark or bright fringe from colors nobody sees. Mipmaps average by alpha, so pixels further away never reach them.
    void bleed();

    static constexpr int kBleedReach = 4;

    // Returns the smallest area that holds every pixel that shows, empty for an image where nothing shows.
    [[nodiscard]] Area getVisibleArea() const noexcept;

    // Whether every pixel shows whole, with an alpha of 1, which the first pixel that does not settles.
    [[nodiscard]] bool isOpaque() const noexcept;

    // Returns the image at half its size in each direction, at least one pixel, averaging each block of two by two by the alpha of its pixels.
    [[nodiscard]] Image halved() const;

    // Makes the mipmaps of the image down to one pixel, which a texture created from it then takes instead of making them on the frame thread.
    void buildMipmaps();
    [[nodiscard]] std::span<const Image> getMipmaps() const noexcept {
        return mipmaps;
    }

  private:
    // The RGBA8 bytes of an image: a vector it was given or made, or the buffer the decoder filled, which a decoded image keeps instead of copying it.
    class Pixels final {
      public:
        Pixels() = default;
        explicit Pixels(std::vector<std::uint8_t> bytes) noexcept;
        Pixels(std::uint8_t* bytes, std::size_t size) noexcept;
        Pixels(const Pixels& other);
        Pixels(Pixels&& other) noexcept = default;
        Pixels& operator=(const Pixels& other);
        Pixels& operator=(Pixels&& other) noexcept = default;
        ~Pixels() = default;

        [[nodiscard]] std::uint8_t* data() noexcept {
            return adopted ? adopted.get() : owned.data();
        }
        [[nodiscard]] const std::uint8_t* data() const noexcept {
            return adopted ? adopted.get() : owned.data();
        }
        [[nodiscard]] std::size_t size() const noexcept {
            return adopted ? adoptedSize : owned.size();
        }
        [[nodiscard]] bool empty() const noexcept {
            return size() == 0;
        }
        [[nodiscard]] std::uint8_t& operator[](std::size_t index) noexcept {
            return data()[index];
        }
        [[nodiscard]] const std::uint8_t& operator[](std::size_t index) const noexcept {
            return data()[index];
        }

      private:
        struct Release {
            void operator()(std::uint8_t* bytes) const noexcept;
        };

        std::vector<std::uint8_t> owned;
        std::unique_ptr<std::uint8_t, Release> adopted;
        std::size_t adoptedSize = 0;
    };

    // The bytes past what an image needs that its decode may allocate, for the tables of the decoder and the buffers of tiny images.
    static constexpr std::size_t kDecodeSlack = 65536;

    Image(int imageWidth, int imageHeight, Pixels data) noexcept;

    // Throws `std::out_of_range` for an area that is not inside the image, and `std::invalid_argument` for bytes that are not four for each pixel of a size.
    void checkInside(const Area& area) const;
    static void checkByteCount(int columns, int rows, std::size_t count);

    // Whether a pixel is fully transparent, so that nothing of it shows.
    [[nodiscard]] bool hasTransparentPixels() const noexcept;

    // The places of the pixels that show and touch a fully transparent one, from the top row on, for a mark of each pixel that is 1 where it shows and 0 elsewhere.
    [[nodiscard]] std::vector<std::uint32_t> findEdges(std::span<const std::uint8_t> shows) const;

    [[nodiscard]] static Image decodeWebp(std::span<const std::uint8_t> encoded, int maxSide, std::string_view file);

    // The bytes of a PNG file that the encoder writes in pieces, with the count of the bytes it asked to write, which the bytes fall short of when a piece could not be kept.
    struct FileOutput {
        std::vector<std::uint8_t> bytes;
        std::size_t requested = 0;
    };

    // Keeps a piece of the file that the encoder writes, as the callback that it calls.
    static void appendFile(void* context, void* data, int size);

    [[nodiscard]] static std::size_t byteCount(int columns, int rows);

    [[nodiscard]] static Area clip(const Area& area, int columns, int rows) noexcept;

    int width = 0;
    int height = 0;
    Pixels pixels;
    std::vector<Image> mipmaps;
};

} // namespace haylen::graphics
