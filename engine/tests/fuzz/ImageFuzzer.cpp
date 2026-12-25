#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "gpu/ImageInfo.hpp"
#include "graphics/HdrImage.hpp"
#include "graphics/KtxLevels.hpp"
#include "graphics/KtxTexture.hpp"
#include "graphics/KtxWriter.hpp"
#include "graphics/SeekableFrames.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/MemoryReader.hpp"

namespace haylen::graphics {

// Decodes each input as an image file. An input that starts like a file of a format with a signature is that file as it is. The first byte of any other input picks a format, PNG, JPEG, GIF, BMP, WebP, Radiance, KTX2 or TGA, and the bytes after it follow the signature of that format, which TGA lacks, so every decoder reads past its signature, or it picks a KTX2 file in frames of Zstandard whose last bytes, those of the table of the frames, the input replaces. The decoder must either make an image of at most 1024 pixels on a side, which bleeds and halves into mipmaps, or the half floats of a Radiance image with its mipmaps, or the levels of a KTX2 file, whole and in rows, or fail with the error of data that is not such an image.
class ImageFuzzer final {
  public:
    static void read(std::span<const std::uint8_t> bytes) {
        if (bytes.empty()) {
            return;
        }

        try {
            decode(makeFile(bytes));
        } catch (const std::runtime_error&) {}
    }

  private:
    static constexpr std::array<std::string_view, 8> kSignatures = {std::string_view("\x89PNG\r\n\x1A\n", 8), "\xFF\xD8\xFF", "GIF89a", "BM", std::string_view("RIFF\xFF\xFF\xFF\x00WEBP", 12), "#?RADIANCE\n", std::string_view("\xABKTX 20\xBB\r\n\x1A\n", 12), ""};

    // The height of the texture in frames, of one pixel in width, which takes three frames.
    static constexpr int kFramedHeight = 150;

    // The first four bytes tell every format that has a signature, and the size of a WebP file follows them.
    [[nodiscard]] static std::vector<std::uint8_t> makeFile(std::span<const std::uint8_t> bytes) {
        const std::string_view input(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        if (std::ranges::any_of(kSignatures, [input](std::string_view signature) { return !signature.empty() && input.starts_with(signature.substr(0, 4)); })) {
            return {bytes.begin(), bytes.end()};
        }

        const std::size_t kind = bytes[0] % (kSignatures.size() + 1);
        if (kind == kSignatures.size()) {
            return makeFramedFile(bytes.subspan(1));
        }

        std::vector<std::uint8_t> file(kSignatures[kind].begin(), kSignatures[kind].end());
        file.insert(file.end(), bytes.begin() + 1, bytes.end());
        return file;
    }

    // The one level of the file ends it, so the frames take its place and the level index takes their length.
    [[nodiscard]] static std::vector<std::uint8_t> makeFramedFile(std::span<const std::uint8_t> table) {
        const std::vector<std::vector<std::uint8_t>> levels{std::vector<std::uint8_t>(kFramedHeight * 4, 90)};
        std::vector<std::uint8_t> file = KtxWriter::write(KtxWriter::Format::rgba8(true), {.width = 1, .height = kFramedHeight}, levels, KtxWriter::kFastestCompression);
        const std::vector<std::uint8_t> frames = SeekableFrames::compress(levels.front(), KtxWriter::kFrameRows * 4, KtxWriter::kFastestCompression, "The level did not compress.");
        file.resize(static_cast<std::size_t>(KtxTexture::readLong(file, KtxTexture::kHeaderBytes)));
        file.insert(file.end(), frames.begin(), frames.end());
        file[KtxTexture::kHeaderBytes + 8] = static_cast<std::uint8_t>(frames.size() & 0xFFU);
        file[KtxTexture::kHeaderBytes + 9] = static_cast<std::uint8_t>(frames.size() >> 8U);

        const std::span<const std::uint8_t> kept = table.last(std::min(table.size(), frames.size()));
        std::ranges::copy(kept, file.end() - static_cast<std::ptrdiff_t>(kept.size()));
        return file;
    }

    static void decode(const std::vector<std::uint8_t>& file) {
        if (HdrImage::isHdr(file)) {
            static_cast<void>(HdrImage::decode(file, kMaxSide).toHalfLevels(true));
            return;
        }

        if (KtxTexture::isKtx(file)) {
            readRows(file);
            static_cast<void>(KtxTexture::read(file, kMaxSide, gpu::Device::Capabilities{}));
            return;
        }

        Image image = Image::decode(file, kMaxSide);
        image.bleed();
        image.buildMipmaps();
    }

    // The rows of a file that fails here still read whole, since a reader of whole levels meets other checks.
    static void readRows(const std::vector<std::uint8_t>& file) {
        try {
            std::optional<KtxLevels> levels = KtxLevels::open(std::make_shared<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(file)), 0, file.size(), kMaxSide, "image.ktx2");
            if (!levels || !levels->openRows()) {
                return;
            }

            for (int level = 0; level < levels->getCount(); ++level) {
                const int rows = gpu::ImageInfo::getRowCount(*levels->getFormat(), std::max(levels->getHeight() >> level, 1));
                for (int first = 0; first < rows; first += kPartRows) {
                    const int count = std::min(kPartRows, rows - first);
                    static_cast<void>(levels->decodeRows(level, first, count, levels->readRows(level, first, count)));
                }
            }
        } catch (const std::runtime_error&) {}
    }

    static constexpr int kMaxSide = 1024;
    static constexpr int kPartRows = 50;
};

} // namespace haylen::graphics

// The entry point libFuzzer calls with each input it generates.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::graphics::ImageFuzzer::read(std::span(data, size));
    return 0;
}
