#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/Image.hpp"
#include "model/KtxFileWriter.hpp"
#include "model/TextureLevels.hpp"

namespace haylen::tools::model {

// Encodes an image of an app into the KTX2 texture that its devices read, as the `textures` profiles of `haylen.json` ask: an image of 8 bits for each channel or of high dynamic range that the decoders of the engine read, such as a PNG, JPEG or Radiance file, or an OpenEXR image. The format is UASTC or ETC1S of Basis Universal, which every device transcodes, ASTC, BC7 for images of 8 bits and BC6H for images of high dynamic range, or the plain values, 8 bits for each channel or half floats of linear light. A larger image halves until it fits the largest size, the mip levels average the linear light, or the values of an image of linear values, and the directions of a normal map keep their length in every level.
class TextureEncoder final {
  public:
    enum class Format : std::uint8_t {
        Uastc,
        Etc1s,
        Astc,
        Bc,
        None,
    };

    enum class ColorSpace : std::uint8_t {
        Srgb,
        Linear,
    };

    // What an encoding does. The type `TextureEncoding` of the type registry describes them.
    struct Options {
        Format format = Format::None;
        double quality = 0.5;
        bool mipmaps = false;
        std::uint32_t maxSize = graphics::Image::kMaxSide;
        bool normalMap = false;
        ColorSpace colorSpace = ColorSpace::Srgb;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // The texture that an encoding made: its size, its levels, the name of its encoding for people and the bytes of its KTX2 file.
    struct Result {
        int width = 0;
        int height = 0;
        std::size_t levels = 0;
        std::string encoding{};
        std::vector<std::uint8_t> file{};
    };

    // Encodes the data of an image of at most `maxSide` pixels on a side. The name of the file only names it in the errors. Throws `std::runtime_error` with a sentence that names the file for an image that is damaged, that Haylen does not read or that is too large, and `std::invalid_argument` for ETC1S of an image of high dynamic range.
    [[nodiscard]] static Result encode(std::span<const std::uint8_t> image, const Options& options, int maxSide, std::string_view file);

    // Reads the image at `input` and writes its texture at `output`, through a temporary file beside it that replaces the texture only once it is whole.
    static Result write(const std::filesystem::path& input, const std::filesystem::path& output, const Options& options);

  private:
    [[nodiscard]] static TextureLevels read(std::span<const std::uint8_t> image, const Options& options, int maxSide, std::string_view file);
    [[nodiscard]] static KtxFileWriter::Format chooseAstc(const TextureLevels& levels, const Options& options);
    [[nodiscard]] static std::vector<std::uint8_t> toBytes(std::span<const std::uint16_t> halves);
};

} // namespace haylen::tools::model

namespace haylen::core {

template <> struct EnumNames<haylen::tools::model::TextureEncoder::Format> : EnumTable<haylen::tools::model::TextureEncoder::Format> {
    static constexpr std::array<Entry, 5> kNames{{{"uastc", Value::Uastc}, {"etc1s", Value::Etc1s}, {"astc", Value::Astc}, {"bc", Value::Bc}, {"none", Value::None}}};
};

template <> struct EnumNames<haylen::tools::model::TextureEncoder::ColorSpace> : EnumTable<haylen::tools::model::TextureEncoder::ColorSpace> {
    static constexpr std::array<Entry, 2> kNames{{{"srgb", Value::Srgb}, {"linear", Value::Linear}}};
};

} // namespace haylen::core
