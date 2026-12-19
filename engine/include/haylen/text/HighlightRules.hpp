#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::text {

// The rules of a language that `text::RuleHighlighter` reads, as data: keywords by token, the characters of identifiers, numbers, calls, operators, punctuation, and regions such as strings and comments with their delimiters, escapes and the regions they may hold. Each token has a name, such as `keyword` or `string`, and a number, its place in the list of tokens, which the ranges of the highlighter carry.
class HighlightRules final {
  public:
    // A delimiter that may hold a run of one repeated character, such as the `=` of the long brackets of Lua, whose length the end must repeat.
    struct Delimiter {
        std::string prefix;
        std::string suffix;
        bool repeats = false;
    };

    struct Region {
        std::string name;
        std::uint32_t token = 0;
        Delimiter begin;
        Delimiter end;

        // A region without an end delimiter ends with its line.
        bool endsWithLine = false;
        bool multiline = true;
        bool root = true;
        char level = '\0';
        char escape = '\0';
        std::optional<std::uint32_t> escapeToken;
        std::vector<std::uint32_t> contains;

        // A region whose end is followed on its line by this text, after spaces, takes the other token, such as the keys of JSON.
        std::string followedBy;
        std::uint32_t followedToken = 0;
    };

    // The built-in rules, for Lua, JSON and the Haylen shader language.
    enum class BuiltIn : std::uint8_t {
        Lua,
        Json,
        Shader,
    };

    static constexpr std::size_t kMaxTokens = 256;
    static constexpr std::size_t kMaxRegions = 64;
    static constexpr std::size_t kMaxWords = 4096;
    static constexpr std::size_t kMaxDelimiter = 16;
    static constexpr std::size_t kMaxLevel = 255;

    // Reads the rules of a file, naming the file in every error.
    [[nodiscard]] static HighlightRules parse(std::string_view text, std::string_view file);

    // Reads rules that the subject names in every error, such as a Lua table.
    [[nodiscard]] static HighlightRules fromJson(const core::Json& rules, std::string_view subject);

    [[nodiscard]] static HighlightRules getBuiltIn(std::string_view name);

    [[nodiscard]] const std::string& getName() const noexcept;
    [[nodiscard]] std::span<const std::string> getTokens() const noexcept;
    [[nodiscard]] std::optional<std::uint32_t> findToken(std::string_view token) const;
    [[nodiscard]] std::span<const Region> getRegions() const noexcept;
    [[nodiscard]] std::optional<std::uint32_t> findKeyword(std::string_view word) const;
    [[nodiscard]] std::optional<std::uint32_t> getNumberToken() const noexcept;
    [[nodiscard]] std::optional<std::uint32_t> getCallToken() const noexcept;
    [[nodiscard]] std::optional<std::uint32_t> getPunctuationToken(char character) const noexcept;

    // The longest operator that starts the text, with its length.
    [[nodiscard]] std::optional<std::pair<std::size_t, std::uint32_t>> matchOperator(std::string_view text) const noexcept;

    // Whether a byte starts or continues an identifier. Letters and every byte of a character outside ASCII do both, digits only continue one.
    [[nodiscard]] bool isIdentifierStart(unsigned char character) const noexcept;
    [[nodiscard]] bool isIdentifierPart(unsigned char character) const noexcept;

  private:
    struct Hash {
        using is_transparent = void;

        [[nodiscard]] std::size_t operator()(std::string_view value) const noexcept {
            return std::hash<std::string_view>{}(value);
        }
    };

    struct Reader {
        HighlightRules& rules;
        std::string subject;

        [[nodiscard]] std::uint32_t readToken(const core::Json& value, const std::string& where);
        [[nodiscard]] std::string readText(const core::Json& value, const std::string& where, std::size_t maxLength) const;
        [[nodiscard]] char readCharacter(const core::Json& value, const std::string& where) const;
        [[nodiscard]] Delimiter readDelimiter(const core::Json& value, const std::string& where, char level) const;
        void readIdentifiers(const core::Json& value);
        void readKeywords(const core::Json& value);
        void readOperators(const core::Json& value);
        void readPunctuation(const core::Json& value);
        void readRegions(const core::Json& value);
        void readRegion(const core::Json& value, std::size_t number, std::vector<std::vector<std::string>>& contained);
        [[nodiscard]] static std::string keyOf(std::string_view key, const std::string& owner);
    };

    std::string name;
    std::vector<std::string> tokens;
    std::unordered_map<std::string, std::uint32_t, Hash, std::equal_to<>> keywords;
    std::vector<std::pair<std::string, std::uint32_t>> operators;
    std::array<std::int16_t, 128> punctuation{};
    std::array<bool, 128> identifierStarts{};
    std::array<bool, 128> identifierParts{};
    std::vector<Region> regions;
    std::optional<std::uint32_t> numberToken;
    std::optional<std::uint32_t> callToken;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::HighlightRules::BuiltIn> : EnumTable<haylen::text::HighlightRules::BuiltIn> {
    static constexpr std::array<Entry, 3> kNames{{{"lua", Value::Lua}, {"json", Value::Json}, {"shader", Value::Shader}}};
};

} // namespace haylen::core
