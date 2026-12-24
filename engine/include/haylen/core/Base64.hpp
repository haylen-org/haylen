#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"

namespace haylen::core {

// Reads and writes bytes as Base64 text, such as the tile layers of maps, the `data:` URIs of glTF files and the binary values of JSON.
class Base64 final {
  public:
    // The characters of the text. The alphabet `Url` writes `-` and `_` in place of `+` and `/` and no padding, for the text of an address or the name of a file.
    enum class Alphabet : std::uint8_t {
        Standard,
        Url,
    };

    // Returns the bytes of the text, skipping white space, or nothing when it holds a character outside the alphabet, a last group of one character or padding that does not end it and fill its last group.
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> decode(std::string_view text, Alphabet alphabet = Alphabet::Standard);

    // Returns the text of the bytes, which the standard alphabet pads to groups of four characters.
    [[nodiscard]] static std::string encode(std::span<const std::uint8_t> bytes, Alphabet alphabet = Alphabet::Standard);

  private:
    static constexpr std::string_view kStandard = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    static constexpr std::string_view kUrl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

    [[nodiscard]] static std::array<int, 256> makeTable(std::string_view characters) noexcept;
};

template <> struct EnumNames<Base64::Alphabet> : EnumTable<Base64::Alphabet> {
    static constexpr std::array<Entry, 2> kNames{{{"standard", Value::Standard}, {"url", Value::Url}}};
};

} // namespace haylen::core
