#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {

// Writes the image files of textures of any kind and format and of render targets, which other programs open and the engine reads back. The GPU copies the pixels without the frame thread waiting, and the task pool encodes the file. A PNG file holds one layer of one mip level in 8 bits a channel, with the values of the texture clamped to them and straight colors. A JPEG file holds the same without its alpha. An OpenEXR file holds one layer of one mip level as linear light above 1 and below 0 too, with colors multiplied by their alpha, in half floats, or in whole floats for a format that holds them. A KTX2 file holds the whole texture, every mip level of every layer, face and slice, with straight colors, in 8 bits a channel in the color space of the texture for a format that fits them, and otherwise in half floats or whole floats of linear light.
class TextureWriter final {
  public:
    enum class Format : std::uint8_t {
        Png,
        Jpeg,
        Exr,
        Ktx2,
    };

    struct Options {
        // The layer of the mip level that a PNG, a JPEG or an OpenEXR file holds.
        Device::TextureLayer place{};

        // How hard Zstandard compresses the levels of a KTX2 file, from 1, the fastest, to 19, the smallest file, and `kDefaultCompression` without a value. No other format takes it.
        std::optional<int> compression = std::nullopt;

        // The quality of a JPEG file, from 1, the smallest file, to `Image::kBestJpegQuality`, and `Image::kDefaultJpegQuality` without a value. No other format takes it.
        std::optional<int> quality = std::nullopt;
    };

    static constexpr int kDefaultCompression = 3;

    // Receives the bytes of the file, or the reason it could not be written.
    using Callback = std::function<void(std::optional<std::vector<std::uint8_t>> file, const std::string& error)>;

    TextureWriter() = delete;

    // The format that the extension of a path names, `.png`, `.jpg`, `.jpeg`, `.exr` or `.ktx2`, or nothing for any other one.
    [[nodiscard]] static std::optional<Format> findFormat(std::string_view path) noexcept;

    // Encodes the texture as the frame that asks leaves it and hands the file to the callback on the frame thread in a later frame, which a call whose owner ended never does. The layers of a KTX2 file larger than what one frame reads follow in the next frames, so a texture that changes meanwhile gives them as they are then. Throws `std::invalid_argument` as `Device::readTexture` does, for a compression or a quality out of its range or of another format, and for a place that is not the first one in a KTX2 file, which holds them all.
    static void encode(Device& device, core::JobSystem& jobs, const Texture& texture, Format format, const Options& options, Callback done, core::Lifetime owner = {});

  private:
    // The files that one call makes from the layers of its texture as they arrive.
    struct Ktx2File;

    // How the texture holds its colors: with the curve of sRGB, which light leaves, and multiplied by their alpha.
    struct Colors {
        bool encoded = false;
        bool premultiplied = false;
    };

    // The bytes that the reads of a KTX2 file hold at once, on the GPU and on the way to the task pool.
    static constexpr std::size_t kMaxReadBytes = std::size_t{64} * 1024U * 1024U;

    static void checkOptions(Format format, const Options& options);
    [[nodiscard]] static Colors getColors(const Texture& texture) noexcept;
    [[nodiscard]] static bool holdsWholeFloats(gpu::Device::PixelFormat format) noexcept;
    static void encodeImage(Device& device, core::JobSystem& jobs, const Texture& texture, Format format, const Options& options, Callback done, const core::Lifetime& owner);
    static void encodeExr(Device& device, core::JobSystem& jobs, const Texture& texture, Device::TextureLayer place, Callback done, const core::Lifetime& owner);
    static void encodeKtx2(Device& device, core::JobSystem& jobs, const Texture& texture, int compression, Callback done, const core::Lifetime& owner);
    static void readLayers(const std::shared_ptr<Ktx2File>& file);
    static void readLayer(const std::shared_ptr<Ktx2File>& file, Device::TextureLayer place, std::size_t readBytes);
    static void keepLayer(const std::shared_ptr<Ktx2File>& file, Device::TextureLayer place, std::size_t readBytes, std::vector<std::uint8_t> pixels);
    static void finish(const std::shared_ptr<Ktx2File>& file);
    static void fail(Ktx2File& file, const std::string& error);

    // Turns the values of a texture into linear light, with straight colors or colors multiplied by their alpha. A color without alpha that a render target holds is light that adds up, and stays.
    static void toLight(std::vector<float>& values, Colors colors, bool multiplied) noexcept;
    [[nodiscard]] static std::vector<std::uint8_t> packFloats(const std::vector<float>& values, bool whole);
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::TextureWriter::Format> : EnumTable<haylen::graphics::TextureWriter::Format> {
    static constexpr std::array<Entry, 4> kNames{{{"png", Value::Png}, {"jpeg", Value::Jpeg}, {"exr", Value::Exr}, {"ktx2", Value::Ktx2}}};
};

} // namespace haylen::core
