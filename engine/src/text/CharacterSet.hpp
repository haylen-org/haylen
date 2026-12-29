#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace haylen::text {

// The characters that a field takes, written as a text of single characters and of ranges, such as `A-Z0-9_`. A dash at the start or the end of the text, or right after a range, stands for itself.
class CharacterSet final {
  public:
    CharacterSet() = default;

    // Reads the text of a set, and throws with the reason for a range that runs backward, such as `z-a`.
    explicit CharacterSet(std::string_view value);

    [[nodiscard]] bool contains(char32_t codePoint) const noexcept;

    [[nodiscard]] const std::string& getText() const noexcept {
        return text;
    }

  private:
    // The first and the last character of a range, which are the same one for a single character.
    struct Range {
        char32_t first = 0;
        char32_t last = 0;
    };

    std::string text;
    std::vector<Range> ranges;
};

} // namespace haylen::text
