#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::core {

// Reads and writes bytes as hexadecimal text, two digits for each byte, such as the digest of a file or the key of a player.
class Hex final {
  public:
    // Returns the bytes of the text, whose letters may be lowercase or uppercase, or nothing when it holds another character or an odd count of digits.
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> decode(std::string_view text);

    // Returns the text of the bytes in lowercase.
    [[nodiscard]] static std::string encode(std::span<const std::uint8_t> bytes);

  private:
    static constexpr std::string_view kDigits = "0123456789abcdef";
};

} // namespace haylen::core
