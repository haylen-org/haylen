#include "localization/PluralRuleTable.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <limits>
#include <optional>
#include <span>
#include <utility>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::localization {

PluralRuleTable::PluralRuleTable(std::string_view kind) {
    const std::span<const std::uint8_t> file = core::EmbeddedFiles::getPluralRules();
    const core::Json document = core::JsonReader::parse({reinterpret_cast<const char*>(file.data()), file.size()}, kName);
    const core::JsonReader entries = core::JsonReader(document, kName).at(kind);
    shared.reserve(entries.size());
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const core::JsonReader entry = entries.item(index);
        const core::JsonReader conditions = entry.at("rules");
        Rules rules;
        for (const auto& [name, category] : core::EnumNames<PluralRuleClient::Category>::kNames) {
            if (const std::optional<core::JsonReader> condition = conditions.find(name)) {
                rules.push_back({.category = category, .alternatives = parse(condition->readText())});
            }
        }

        const core::JsonReader names = entry.at("languages");
        for (std::size_t language = 0; language < names.size(); ++language) {
            languages.emplace(names.item(language).readText(), shared.size());
        }

        shared.push_back(std::move(rules));
    }
}

const PluralRuleTable& PluralRuleTable::getCardinal() {
    static const PluralRuleTable& table = *new const PluralRuleTable("cardinal");
    return table;
}

const PluralRuleTable& PluralRuleTable::getOrdinal() {
    static const PluralRuleTable& table = *new const PluralRuleTable("ordinal");
    return table;
}

PluralRuleClient::Category PluralRuleTable::select(std::string_view language, double count) const noexcept {
    const Rules* rules = findRules(language);
    if (rules == nullptr) {
        return PluralRuleClient::Category::Other;
    }

    const Digits digits = readDigits(count);
    for (const Rule& rule : *rules) {
        if (std::ranges::any_of(rule.alternatives, [&digits](const Condition& condition) { return holds(condition, digits); })) {
            return rule.category;
        }
    }

    return PluralRuleClient::Category::Other;
}

const PluralRuleTable::Rules* PluralRuleTable::findRules(std::string_view language) const noexcept {
    while (!language.empty()) {
        if (const auto found = languages.find(language); found != languages.end()) {
            return &shared[found->second];
        }

        const std::size_t last = language.rfind('-');
        language = language.substr(0, last == std::string_view::npos ? 0 : last);
    }

    return nullptr;
}

// Reads a condition such as `v = 0 and i % 10 = 1 or f % 10 = 1`, whose words the tool separates with one space, and `and` binds closer than `or`.
std::vector<PluralRuleTable::Condition> PluralRuleTable::parse(std::string_view text) {
    std::vector<Condition> alternatives(1);
    while (!text.empty()) {
        Relation relation;
        relation.operand = core::EnumNames<Operand>::fromName(takeUntil(text, " ")).value();
        std::string_view sign = takeUntil(text, " ");
        if (sign == "%") {
            relation.modulo = readNumber(takeUntil(text, " "));
            sign = takeUntil(text, " ");
        }

        relation.excluded = sign == "!=";
        relation.ranges = parseRanges(takeUntil(text, " "));
        alternatives.back().push_back(std::move(relation));
        if (takeUntil(text, " ") == "or") {
            alternatives.emplace_back();
        }
    }

    return alternatives;
}

// Reads a list such as `3..10,13`, where a number alone is a range of one.
std::vector<PluralRuleTable::Range> PluralRuleTable::parseRanges(std::string_view text) {
    std::vector<Range> ranges;
    while (!text.empty()) {
        std::string_view high = takeUntil(text, ",");
        const std::string_view low = takeUntil(high, "..");
        ranges.push_back({.low = readNumber(low), .high = readNumber(high.empty() ? low : high)});
    }

    return ranges;
}

// Returns the text before the separator, or all of it without one, and leaves what follows.
std::string_view PluralRuleTable::takeUntil(std::string_view& text, std::string_view separator) noexcept {
    const std::size_t end = text.find(separator);
    const std::string_view taken = text.substr(0, end);
    text = end == std::string_view::npos ? std::string_view() : text.substr(end + separator.size());
    return taken;
}

std::uint64_t PluralRuleTable::readNumber(std::string_view text) noexcept {
    std::uint64_t number = 0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

PluralRuleTable::Digits PluralRuleTable::readDigits(double count) noexcept {
    if (!std::isfinite(count)) {
        return {};
    }

    // The fraction digits come from the shortest form of the count with up to six decimals, as text would show it. The text holds every digit of the largest count, so its decimal point is always there.
    std::array<char, std::numeric_limits<double>::max_exponent10 + 10> digits{};
    std::snprintf(digits.data(), digits.size(), "%.6f", std::fabs(count));
    std::string_view text(digits.data());
    const std::string_view integer = takeUntil(text, ".");
    const std::string_view fraction = text.substr(0, text.find_last_not_of('0') + 1);
    return {.integer = integer.size() > kIntegerDigits ? kLargestInteger : readNumber(integer), .fraction = readNumber(fraction), .fractionLength = fraction.size()};
}

bool PluralRuleTable::holds(const Condition& condition, const Digits& digits) noexcept {
    return std::ranges::all_of(condition, [&digits](const Relation& relation) { return holds(relation, digits); });
}

// The ranges hold whole numbers alone, so a count with a fraction, such as 1.5, is outside every range of the operand `n`.
bool PluralRuleTable::holds(const Relation& relation, const Digits& digits) noexcept {
    if (relation.operand == Operand::N && digits.fractionLength > 0) {
        return relation.excluded;
    }

    const std::uint64_t operand = getOperand(relation.operand, digits);
    const std::uint64_t value = relation.modulo == 0 ? operand : operand % relation.modulo;
    const bool inside = std::ranges::any_of(relation.ranges, [value](const Range& range) { return value >= range.low && value <= range.high; });
    return inside != relation.excluded;
}

// A count is never a compact number, so its exponent is 0.
std::uint64_t PluralRuleTable::getOperand(Operand operand, const Digits& digits) noexcept {
    switch (operand) {
    case Operand::N:
    case Operand::I:
        return digits.integer;
    case Operand::V:
        return digits.fractionLength;
    case Operand::F:
    case Operand::T:
        return digits.fraction;
    case Operand::E:
        return 0;
    }

    return 0;
}

} // namespace haylen::localization
