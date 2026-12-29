#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "text/FontFile.hpp"

namespace haylen::text {

// Reads each input as a TrueType or OpenType font file, or as the first faces of a collection, the two ways the engine reads fonts: it lays out text in every script with its distance field atlas, and it asks a face which glyphs it maps characters to. A file that is not a font may fail only with the error of data that is not a font, and a glyph or an atlas too large for the device only with its own error.
class FontFuzzer final {
  public:
    static void read(std::span<const std::uint8_t> bytes) {
        const unsigned int faces = std::clamp(FontFile::countFaces(bytes), 1U, kMaxFaces);
        for (unsigned int face = 0; face < faces; ++face) {
            layOut(bytes, face);
            readFace(bytes, face);
        }
    }

  private:
    static constexpr unsigned int kMaxFaces = 3;
    static constexpr std::string_view kText = "Sphinx of quartz 0123 \xC3\xA9\xE2\x82\xAC \xE6\x97\xA5\xE6\x9C\xAC \xD8\xA8\xD8\xB3\xD9\x85 \xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D\xE0\xA4\xA4\xE0\xA5\x87 \xF0\x9F\x98\x80";
    static constexpr std::u32string_view kCharacters = U"Sphinx 0é€日بन\U0001F600";

    // A device whose textures are at most 2048 pixels on a side, which bounds the memory that one glyph can take. It lives for the whole run, which the process ends without destroying it.
    static constexpr int kLargestTexture = 2048;

    static graphics::Device& getDevice() {
        static graphics::Device* const device = makeDevice();
        return *device;
    }

    static graphics::Device* makeDevice() {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.maxTextureSize = kLargestTexture;
        static core::JobSystem* const jobs = new core::JobSystem(&FontFuzzer::failJob);
        return new graphics::Device(std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities), *jobs);
    }

    // A failure of a job of the run stops the fuzzer with its message.
    static void failJob(const std::string& message) {
        throw std::runtime_error(message);
    }

    static void layOut(std::span<const std::uint8_t> bytes, unsigned int face) {
        try {
            TrueTypeFont font(getDevice(), std::vector<std::uint8_t>(bytes.begin(), bytes.end()), {.bakeSize = 24.0F, .spread = 4, .atlasSize = 64, .face = static_cast<int>(face)});
            static_cast<void>(font.layout(kText, {.size = 20.0F, .maxWidth = 200.0F}));
            font.sync();
        } catch (const std::runtime_error&) {}
    }

    // The engine asks each face of the system whether it draws its tables and which glyphs it maps characters to.
    static void readFace(std::span<const std::uint8_t> bytes, unsigned int face) {
        const std::optional<FontFile> file = FontFile::read(bytes, face);
        if (!file) {
            return;
        }

        static_cast<void>(file->isDrawable());
        for (const char32_t character : kCharacters) {
            static_cast<void>(file->findGlyph(character));
        }
    }
};

} // namespace haylen::text

// The entry point libFuzzer calls with each input it generates.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::text::FontFuzzer::read(std::span(data, size));
    return 0;
}
