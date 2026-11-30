#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::core {

// Reads and writes the Base64 text of data files, such as the tile layers of maps, the SPIR-V modules of shader packages and the `data:` URIs of glTF files.
class Base64 final {
  public:
    // Returns the bytes of the text, skipping white space, or nothing when it holds a character outside the Base64 alphabet, a last group of one character or padding that does not end it and fill its last group.
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> decode(std::string_view text);

    // Returns the text of the bytes with the padding that fills its last group of four characters.
    [[nodiscard]] static std::string encode(std::span<const std::uint8_t> bytes);

  private:
    static constexpr std::string_view kAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    [[nodiscard]] static std::array<int, 256> makeTable() noexcept;
};

} // namespace haylen::core
