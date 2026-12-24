#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/localization/PluralRuleClient.hpp"

namespace haylen::localization {

// The plural rules of every language of the CLDR that `engine/data/plural-rules.json` holds, which `haylen_art.cldr_tables` writes. A language finds its rules by its own tag or by its tag without its last subtags, and a language without rules uses `other` for every count.
class PluralRuleTable final {
  public:
    // The numbers that the rules read from a count, by the letters of the Unicode rules: the count itself, its integer digits, how many fraction digits it shows, those digits with and without their trailing zeros, and the exponent of a compact number.
    enum class Operand : std::uint8_t {
        N,
        I,
        V,
        F,
        T,
        E,
    };

    [[nodiscard]] static const PluralRuleTable& getCardinal();
    [[nodiscard]] static const PluralRuleTable& getOrdinal();

    [[nodiscard]] PluralRuleClient::Category select(std::string_view language, double count) const noexcept;

  private:
    struct Range {
        std::uint64_t low = 0;
        std::uint64_t high = 0;
    };

    // A relation such as `n % 10 = 2..4,9`, whose modulo is 0 where it has none, and which `!=` turns around.
    struct Relation {
        Operand operand = Operand::N;
        std::uint64_t modulo = 0;
        bool excluded = false;
        std::vector<Range> ranges;
    };

    // The relations that hold together, which `and` joins.
    using Condition = std::vector<Relation>;

    // A category with the conditions that pick it, which `or` joins.
    struct Rule {
        PluralRuleClient::Category category = PluralRuleClient::Category::Other;
        std::vector<Condition> alternatives;
    };

    using Rules = std::vector<Rule>;

    // A count as its shortest decimal form shows it, which holds no trailing zeros.
    struct Digits {
        std::uint64_t integer = 0;
        std::uint64_t fraction = 0;
        std::uint64_t fractionLength = 0;
    };

    static constexpr std::string_view kName = "plural-rules.json";

    // A count with more integer digits than these reads as the smallest number above them, which every rule takes like any other multiple of a million.
    static constexpr std::size_t kIntegerDigits = 18;
    static constexpr std::uint64_t kLargestInteger = 1'000'000'000'000'000'000;

    explicit PluralRuleTable(std::string_view kind);

    [[nodiscard]] const Rules* findRules(std::string_view language) const noexcept;
    [[nodiscard]] static std::vector<Condition> parse(std::string_view text);
    [[nodiscard]] static std::vector<Range> parseRanges(std::string_view text);
    [[nodiscard]] static std::string_view takeUntil(std::string_view& text, std::string_view separator) noexcept;
    [[nodiscard]] static std::uint64_t readNumber(std::string_view text) noexcept;
    [[nodiscard]] static Digits readDigits(double count) noexcept;
    [[nodiscard]] static bool holds(const Condition& condition, const Digits& digits) noexcept;
    [[nodiscard]] static bool holds(const Relation& relation, const Digits& digits) noexcept;
    [[nodiscard]] static std::uint64_t getOperand(Operand operand, const Digits& digits) noexcept;

    std::vector<Rules> shared;
    std::map<std::string, std::size_t, std::less<>> languages;
};

} // namespace haylen::localization

namespace haylen::core {

template <> struct EnumNames<haylen::localization::PluralRuleTable::Operand> : EnumTable<haylen::localization::PluralRuleTable::Operand> {
    static constexpr std::array<Entry, 6> kNames{{{"n", Value::N}, {"i", Value::I}, {"v", Value::V}, {"f", Value::F}, {"t", Value::T}, {"e", Value::E}}};
};

} // namespace haylen::core
