#include "runtime/cldr/Locales.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/Utf8.hpp"

namespace haylen::platform::cldr {

Locales::Locales() {
    const std::span<const std::uint8_t> file = core::EmbeddedFiles::getCldrLocales();
    document = core::JsonReader::parse({reinterpret_cast<const char*>(file.data()), file.size()}, kName);
}

const Locale& Locales::find(std::string_view language) {
    if (const auto known = locales.find(language); known != locales.end()) {
        return known->second;
    }

    return locales.emplace(std::string(language), read(resolve(language).value_or(std::string(kRoot)))).first->second;
}

bool Locales::has(std::string_view language) const {
    return resolve(language).has_value();
}

int Locales::getCurrencyDigits(std::string_view code) const {
    const core::JsonReader root(document, kName);
    return root.at("currencyDigits").readWhole<int>(code, kCurrencyDigits);
}

// A tag that no locale and no alias names loses its last subtag until one does, so `de-AT-1996` finds `de-AT` and `xx` finds none.
std::optional<std::string> Locales::resolve(std::string_view language) const {
    const core::JsonReader root(document, kName);
    const core::JsonReader entries = root.at("locales");
    const core::JsonReader aliases = root.at("aliases");
    std::string tag(language);
    while (!tag.empty()) {
        if (entries.find(tag)) {
            return tag;
        }

        if (const std::optional<core::JsonReader> alias = aliases.find(tag)) {
            return alias->readText();
        }

        const std::size_t last = tag.rfind('-');
        tag.resize(last == std::string::npos ? 0 : last);
    }

    return std::nullopt;
}

// A locale starts from the forms of its farthest parent and takes the forms of each nearer one over them.
Locale Locales::read(const std::string& id) const {
    const core::JsonReader root(document, kName);
    const core::JsonReader entries = root.at("locales");
    std::vector<core::JsonReader> chain;
    for (std::optional<core::JsonReader> entry = entries.at(id); entry; entry = entries.find(entry->readText("parent", ""))) {
        chain.push_back(*entry);
    }

    Locale locale;
    for (auto entry = chain.rbegin(); entry != chain.rend(); ++entry) {
        apply(*entry, locale);
    }

    return locale;
}

void Locales::apply(const core::JsonReader& entry, Locale& locale) {
    if (const std::optional<core::JsonReader> digits = entry.find("digits")) {
        const std::string text = digits->readText();
        std::size_t offset = 0;
        for (std::string& digit : locale.digits) {
            const std::size_t start = offset;
            static_cast<void>(core::Utf8::decode(text, offset));
            digit = text.substr(start, offset - start);
        }
    }

    entry.readInto("decimalMark", locale.decimalMark);
    entry.readInto("groupMark", locale.groupMark);
    entry.readInto("percentSign", locale.percentSign);
    entry.readInto("minusSign", locale.minusSign);
    entry.readInto("minimumGroupingDigits", locale.minimumGroupingDigits);
    entry.readInto("decimal", locale.decimal);
    entry.readInto("percent", locale.percent);
    entry.readInto("currency", locale.currency);
    if (const std::optional<core::JsonReader> compact = entry.find("compact")) {
        locale.compact.clear();
        for (const auto& power : compact->getValue().items()) {
            Locale::Compact scale{.power = static_cast<int>(power.key().size()) - 1, .forms = {}};
            const core::JsonReader patterns = compact->at(power.key());
            for (const auto& category : power.value().items()) {
                scale.forms.emplace(category.key(), patterns.at(category.key()).readText());
            }

            locale.compact.push_back(std::move(scale));
        }
    }

    if (const std::optional<core::JsonReader> currencies = entry.find("currencies")) {
        locale.currencies.clear();
        for (const auto& currency : currencies->getValue().items()) {
            locale.currencies.emplace(currency.key(), currencies->at(currency.key()).readText());
        }
    }

    readTexts(entry, "dates", locale.dates);
    entry.readInto("time", locale.time);
    readTexts(entry, "dateTimes", locale.dateTimes);
    readTexts(entry, "months", locale.months);
    readTexts(entry, "shortMonths", locale.shortMonths);
    readTexts(entry, "standaloneMonths", locale.standaloneMonths);
    readTexts(entry, "standaloneShortMonths", locale.standaloneShortMonths);
    readTexts(entry, "days", locale.days);
    readTexts(entry, "shortDays", locale.shortDays);
    readTexts(entry, "standaloneDays", locale.standaloneDays);
    readTexts(entry, "standaloneShortDays", locale.standaloneShortDays);
    entry.readInto("am", locale.am);
    entry.readInto("pm", locale.pm);
    readTexts(entry, "eras", locale.eras);
    if (const std::optional<core::JsonReader> periods = entry.find("periods")) {
        locale.periods.clear();
        for (std::size_t index = 0; index < periods->size(); ++index) {
            const core::JsonReader period = periods->item(index);
            locale.periods.push_back({.from = period.at("from").readWhole<int>(), .before = period.at("before").readWhole<int>(), .name = period.at("name").readText()});
        }
    }

    entry.readInto("firstDay", locale.firstDay);
    if (const std::optional<core::JsonReader> lists = entry.find("lists")) {
        readTexts(*lists, "and", locale.andList);
        readTexts(*lists, "or", locale.orList);
    }
}

} // namespace haylen::platform::cldr
