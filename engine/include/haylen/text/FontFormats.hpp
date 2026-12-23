#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedList.hpp"
#include "haylen/text/FontFormat.hpp"

namespace haylen::text {

// The formats of font files, which the font library holds, plugins of any language reach as the registry `haylen.text.FontFormats` of the contract, and every font file that the engine reads goes through, those of the system included. It starts with the format of the engine, of TrueType and OpenType fonts and collections, and a file that a format of a plugin recognizes reads through it before the engine, the format added last first. A plugin whose files load as `font` by their extension also adds that extension with `assets::Manager::addExtensions`. Any thread may read a file while the frame thread adds a format.
class FontFormats final {
  public:
    FontFormats();

    FontFormats(const FontFormats&) = delete;
    FontFormats& operator=(const FontFormats&) = delete;

    // Adds a format until its owner ends or the connection is disconnected. Throws `std::invalid_argument` for a format without extensions or with an extension that does not start with a dot.
    core::Connection add(std::shared_ptr<const FontFormat> format, core::Lifetime owner);

    // Tells whether a format reads the file.
    [[nodiscard]] bool recognizes(std::span<const std::uint8_t> file) const;

    // Reads a font file through the format that recognizes it. Throws `std::runtime_error` when none does, with the extensions that the formats read, when the data does not read, and when the face of a format gives itself no em square, glyphs or height.
    [[nodiscard]] FontFormat::Decoded decode(std::vector<std::uint8_t> bytes, unsigned int face = 0, std::string_view file = {}) const;

    // The extensions of the files that the formats read, each once.
    [[nodiscard]] std::vector<std::string> getExtensions() const;

  private:
    // The largest em square of a font in font units.
    static constexpr int kMaxUnitsPerEm = 1 << 16;

    [[nodiscard]] std::shared_ptr<const FontFormat> find(std::span<const std::uint8_t> file) const;
    [[nodiscard]] static std::string describe(std::string_view file);
    static void checkFace(const FontFace::Metrics& metrics, std::string_view file);

    core::OwnedList<const FontFormat> formats;
};

} // namespace haylen::text
