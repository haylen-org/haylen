#include "haylen/localization/Catalog.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/localization/LanguageTag.hpp"
#include "haylen/localization/PluralRules.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::localization {

bool Catalog::isPlural(const core::Json& value) {
    if (!value.is_object() || !value.contains("other")) {
        return false;
    }

    for (const auto& [form, text] : value.items()) {
        if (!core::EnumNames<PluralRuleClient::Category>::fromName(form) || !text.is_string()) {
            return false;
        }
    }

    return true;
}

// The depth is that of the entry, from 1 for the keys of the table itself, and the bound keeps a file that nests without end from exhausting the stack.
void Catalog::flatten(const core::JsonReader& value, std::size_t depth, Table& entries) {
    if (depth > kMaxDepth) {
        value.failBecause("nests deeper than " + std::to_string(kMaxDepth) + " levels.");
    }

    if (value.getValue().is_string() || isPlural(value.getValue())) {
        entries[value.getPath()] = value.getValue();
        return;
    }

    if (!value.isObject()) {
        value.fail("a text, a plural form or a group of entries");
    }

    for (const auto& [key, child] : value.getValue().items()) {
        flatten(value.at(key), depth + 1, entries);
    }
}

// A whole number shows without a fraction, and every other value shows as JSON writes it.
void Catalog::appendArgument(std::string& text, const core::Variant& value) {
    switch (value.getKind()) {
    case core::Variant::Kind::String:
        text.append(value.getString());
        return;
    case core::Variant::Kind::Integer:
        appendInteger(text, value.getInteger());
        return;
    case core::Variant::Kind::Number:
        appendNumber(text, value.getNumber());
        return;
    case core::Variant::Kind::Boolean:
        text.append(value.getBool() ? "true" : "false");
        return;
    default:
        text.append(core::VariantJson::toJson(value).dump());
    }
}

void Catalog::appendInteger(std::string& text, std::int64_t number) {
    std::array<char, kNumberSize> written{};
    const std::to_chars_result end = std::to_chars(written.data(), written.data() + written.size(), number);
    text.append(written.data(), end.ptr);
}

void Catalog::appendNumber(std::string& text, double number) {
    if (std::trunc(number) == number && std::abs(number) < kWholeNumberLimit) {
        appendInteger(text, static_cast<std::int64_t>(number));
        return;
    }

    std::array<char, kNumberSize> written{};
    const std::to_chars_result end = std::to_chars(written.data(), written.data() + written.size(), number);
    text.append(written.data(), end.ptr);
}

void Catalog::checkArguments(const core::Variant& arguments) {
    if (!arguments.isNil() && arguments.getKind() != core::Variant::Kind::Map) {
        throw std::invalid_argument("The arguments of a text are a map of their names, or nothing.");
    }
}

const core::Variant* Catalog::findArgument(const core::Variant& arguments, std::string_view name) {
    if (arguments.isNil()) {
        return nullptr;
    }

    const std::span<const std::string> names = arguments.getKeys();
    const auto found = std::ranges::find(names, name);
    return found == names.end() ? nullptr : &arguments.getValues()[static_cast<std::size_t>(found - names.begin())];
}

std::optional<double> Catalog::findCount(const core::Variant& arguments) {
    const core::Variant* count = findArgument(arguments, "count");
    if (count == nullptr) {
        return std::nullopt;
    }

    if (count->getKind() == core::Variant::Kind::Integer) {
        return static_cast<double>(count->getInteger());
    }

    if (count->getKind() == core::Variant::Kind::Number) {
        return count->getNumber();
    }

    return std::nullopt;
}

std::string Catalog::format(std::string_view pattern, const core::Variant& arguments) {
    checkArguments(arguments);
    std::string result;
    appendFormatted(result, pattern, arguments);
    return result;
}

void Catalog::appendFormatted(std::string& text, std::string_view pattern, const core::Variant& arguments) {
    for (std::size_t index = 0; index < pattern.size(); ++index) {
        const char character = pattern[index];
        const bool doubled = index + 1 < pattern.size() && pattern[index + 1] == character;

        if ((character == '{' || character == '}') && doubled) {
            text += character;
            ++index;
            continue;
        }

        const std::size_t close = character == '{' ? pattern.find('}', index + 1) : std::string_view::npos;
        if (close == std::string_view::npos) {
            text += character;
            continue;
        }

        // A placeholder without a matching argument stays in the text, where it is easy to spot.
        const std::string_view name = pattern.substr(index + 1, close - index - 1);
        if (const core::Variant* argument = findArgument(arguments, name)) {
            appendArgument(text, *argument);
        } else {
            text.append(pattern.substr(index, close - index + 1));
        }

        index = close;
    }
}

// Letters take accents, placeholders and the tags of rich text stay as they are, and dots after the text make it a third longer.
std::string Catalog::translatePseudo(std::string_view pattern) {
    constexpr std::string_view kPlain = "aeiouyncAEIOUYNC";
    constexpr std::array<std::string_view, kPlain.size()> kAccented{"á", "é", "í", "ó", "ú", "ý", "ñ", "ç", "Á", "É", "Í", "Ó", "Ú", "Ý", "Ñ", "Ç"};
    std::string result = "« ";
    result.reserve(pattern.size() * 2 + 8);
    std::size_t letters = 0;
    for (std::size_t index = 0; index < pattern.size(); ++index) {
        const char character = pattern[index];
        const std::size_t close = character == '{' || character == '[' ? pattern.find(character == '{' ? '}' : ']', index + 1) : std::string_view::npos;
        if (close != std::string_view::npos) {
            result.append(pattern.substr(index, close - index + 1));
            index = close;
            continue;
        }

        if (std::isalpha(static_cast<unsigned char>(character)) != 0) {
            ++letters;
        }

        const std::size_t plain = kPlain.find(character);
        if (plain == std::string_view::npos) {
            result += character;
        } else {
            result.append(kAccented[plain]);
        }
    }

    result += ' ';
    result.append((letters + 2) / 3, '.');
    result += " »";
    return result;
}

std::optional<text::Direction> Catalog::read(const core::JsonReader& table, Table& entries) {
    table.requireObject();
    std::optional<text::Direction> direction;
    if (const std::optional<core::JsonReader> declared = table.find(kDirectionKey)) {
        direction = core::EnumNames<text::Direction>::fromName(declared->readText());
        if (!direction || *direction == text::Direction::Auto) {
            declared->fail("\"leftToRight\" or \"rightToLeft\"");
        }
    }

    for (const auto& [key, value] : table.getValue().items()) {
        if (key != kDirectionKey) {
            flatten(table.at(key), 1, entries);
        }
    }

    return direction;
}

Catalog::~Catalog() {
    for (const std::shared_ptr<Addition>& addition : additions) {
        addition->ending.disconnect();
        addition->catalog = nullptr;
    }
}

core::Connection Catalog::addTexts(const std::string& name, const core::JsonReader& table, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A localization table needs a language.");
    }

    auto addition = std::make_shared<Addition>();
    addition->language = LanguageTag::normalize(name);
    Table entries;
    addition->direction = read(table, entries);

    Texts& kept = texts[addition->language];
    for (auto& [key, value] : entries) {
        kept[key].push_back({.source = addition.get(), .value = std::move(value)});
    }

    if (std::ranges::find(languages, addition->language) == languages.end()) {
        languages.push_back(addition->language);
    }

    if (fallback.empty()) {
        fallback = addition->language;
    }

    addition->catalog = this;
    additions.push_back(addition);

    // clang-format off
    addition->ending = owner.onEnd([weak = std::weak_ptr<Addition>(addition)] {
        if (const std::shared_ptr<Addition> ended = weak.lock()) {
            ended->disconnect();
        }
    });
    // clang-format on

    resolveLanguage();
    return core::Connection(addition);
}

void Catalog::remove(const Addition& addition) {
    const std::string tag = addition.language;
    Texts& kept = texts.find(tag)->second;
    for (auto entry = kept.begin(); entry != kept.end();) {
        std::erase_if(entry->second, [&addition](const Text& text) { return text.source == &addition; });
        entry = entry->second.empty() ? kept.erase(entry) : std::next(entry);
    }

    std::erase_if(additions, [&addition](const std::shared_ptr<Addition>& candidate) { return candidate.get() == &addition; });
    if (std::ranges::none_of(additions, [&tag](const std::shared_ptr<Addition>& candidate) { return candidate->language == tag; })) {
        texts.erase(tag);
        std::erase(languages, tag);
        if (fallback == tag) {
            fallback = languages.empty() ? std::string() : languages.front();
        }
    }

    resolveLanguage();
}

// The catalog lets go of the link that it calls from, which the caller holds.
void Catalog::Addition::disconnect() {
    if (Catalog* owner = std::exchange(catalog, nullptr)) {
        ending.disconnect();
        owner->remove(*this);
    }
}

void Catalog::Addition::setBlocked(bool value) {
    if (value != blocked && catalog != nullptr) {
        blocked = value;
        ++catalog->revision;
    }
}

void Catalog::setLayer(std::uint64_t layer, const std::string& name, const core::JsonReader& table) {
    if (name.empty()) {
        throw std::invalid_argument("A localization table needs a language.");
    }

    const std::string tag = LanguageTag::normalize(name);
    Table entries;
    const std::optional<text::Direction> direction = read(table, entries);

    auto place = std::ranges::lower_bound(layers, layer, {}, &Layer::number);
    if (place == layers.end() || place->number != layer) {
        place = layers.insert(place, Layer{.number = layer, .tables = {}, .directions = {}});
    }

    place->tables.insert_or_assign(tag, std::move(entries));
    if (direction) {
        place->directions.insert_or_assign(tag, *direction);
    }

    ++revision;
}

void Catalog::removeLayer(std::uint64_t layer) {
    std::erase_if(layers, [layer](const Layer& candidate) { return candidate.number == layer; });
    ++revision;
}

void Catalog::requireLanguage(std::string_view name) const {
    if (!texts.contains(name)) {
        throw std::invalid_argument("No localization table was added for \"" + std::string(name) + "\".");
    }
}

void Catalog::resolveLanguage() {
    ++revision;
    const std::span<const std::string> wanted = choice.empty() ? std::span<const std::string>(systemLanguages) : std::span<const std::string>(&choice, 1);
    for (const std::string& tag : wanted) {
        const std::optional<std::size_t> found = LanguageTag::findBestMatch(tag, languages);
        if (found) {
            language = languages[*found];
            return;
        }
    }

    language = fallback;
}

void Catalog::setLanguage(std::string_view value) {
    choice = LanguageTag::normalize(value);
    resolveLanguage();
}

void Catalog::followSystem() {
    choice.clear();
    resolveLanguage();
}

void Catalog::setSystemLanguages(std::span<const std::string> value) {
    std::vector<std::string> tags;
    tags.reserve(value.size());
    for (const std::string& tag : value) {
        tags.push_back(LanguageTag::normalize(tag));
    }

    systemLanguages = std::move(tags);
    resolveLanguage();
}

void Catalog::setFallback(std::string_view value) {
    std::string tag = LanguageTag::normalize(value);
    requireLanguage(tag);
    fallback = std::move(tag);
    resolveLanguage();
}

text::Direction Catalog::getDirection(std::string_view name) const {
    const std::string tag = LanguageTag::normalize(name);
    requireLanguage(tag);
    for (const Layer& layer : std::views::reverse(layers)) {
        if (const auto found = layer.directions.find(tag); found != layer.directions.end()) {
            return found->second;
        }
    }

    for (const std::shared_ptr<Addition>& addition : std::views::reverse(additions)) {
        if (addition->language == tag && addition->direction && !addition->blocked) {
            return *addition->direction;
        }
    }

    return text::Direction::LeftToRight;
}

core::Connection Catalog::addPluralRules(std::string_view name, PluralRule rule, core::Lifetime owner) {
    std::string tag = LanguageTag::normalize(name);
    if (!rule.select) {
        throw std::invalid_argument(std::format("The plural rules of \"{}\" need the function that picks the category of a count.", tag));
    }

    std::erase_if(pluralRules, [](const std::shared_ptr<AddedRule>& added) { return !added->isConnected(); });
    auto added = std::make_shared<AddedRule>();
    added->language = std::move(tag);
    added->rule = std::move(rule);
    added->changes = ruleChanges;

    // clang-format off
    added->ending = owner.onEnd([weak = std::weak_ptr<AddedRule>(added)] {
        if (const std::shared_ptr<AddedRule> ended = weak.lock()) {
            ended->disconnect();
        }
    });
    // clang-format on

    pluralRules.push_back(added);
    ++revision;
    return core::Connection(added);
}

// A rule is held while it runs, since its function may remove it, such as one that adds another in its place.
PluralRuleClient::Category Catalog::selectPlural(std::string_view name, double count) const {
    if (const std::shared_ptr<const AddedRule> added = findPluralRule(name)) {
        return added->rule.select(count);
    }

    return PluralRules::select(name, count);
}

PluralRuleClient::Category Catalog::selectOrdinal(std::string_view name, double count) const {
    const std::shared_ptr<const AddedRule> added = findPluralRule(name);
    if (!added) {
        return PluralRules::selectOrdinal(name, count);
    }

    return added->rule.selectOrdinal ? added->rule.selectOrdinal(count) : PluralRuleClient::Category::Other;
}

// The language and then each language above it, without its last subtag, look for rules, so `pt-BR` takes the rules of `pt` when it has none of its own.
std::shared_ptr<const Catalog::AddedRule> Catalog::findPluralRule(std::string_view name) const {
    if (pluralRules.empty()) {
        return nullptr;
    }

    std::string_view tag = name;
    while (!tag.empty()) {
        for (const std::shared_ptr<AddedRule>& added : std::views::reverse(pluralRules)) {
            if (added->language == tag && added->isConnected() && !added->isBlocked()) {
                return added;
            }
        }

        const std::size_t dash = tag.rfind('-');
        tag = dash == std::string_view::npos ? std::string_view() : tag.substr(0, dash);
    }

    return nullptr;
}

void Catalog::AddedRule::disconnect() {
    if (!connected) {
        return;
    }

    connected = false;
    ending.disconnect();
    ++*changes;
}

void Catalog::AddedRule::setBlocked(bool value) {
    if (value != blocked) {
        blocked = value;
        ++*changes;
    }
}

// The layers lie over the added texts, the highest first, in the current language and then in the fallback language.
std::pair<const core::Json*, const std::string*> Catalog::find(std::string_view key) const {
    for (const std::string* candidate : {&language, &fallback}) {
        for (const Layer& layer : std::views::reverse(layers)) {
            if (const core::Json* entry = findEntry(layer.tables, *candidate, key)) {
                return {entry, candidate};
            }
        }

        if (const core::Json* entry = findText(*candidate, key)) {
            return {entry, candidate};
        }
    }

    return {nullptr, nullptr};
}

const core::Json* Catalog::findText(std::string_view tag, std::string_view key) const {
    const auto kept = texts.find(tag);
    if (kept == texts.end()) {
        return nullptr;
    }

    const auto entry = kept->second.find(key);
    if (entry == kept->second.end()) {
        return nullptr;
    }

    const auto shown = std::ranges::find_if(entry->second.rbegin(), entry->second.rend(), [](const Text& text) { return !text.source->blocked; });
    return shown != entry->second.rend() ? &shown->value : nullptr;
}

const core::Json* Catalog::findEntry(const Tables& source, std::string_view tag, std::string_view key) {
    const auto found = source.find(tag);
    if (found == source.end()) {
        return nullptr;
    }

    const auto entry = found->second.find(key);
    return entry != found->second.end() ? &entry->second : nullptr;
}

bool Catalog::has(std::string_view key) const {
    return find(key).first != nullptr;
}

std::string Catalog::getText(std::string_view key, const core::Variant& arguments) const {
    std::string text;
    appendText(text, key, arguments);
    return text;
}

void Catalog::appendText(std::string& text, std::string_view key, const core::Variant& arguments) const {
    checkArguments(arguments);
    auto [entry, entryLanguage] = find(key);
    if (entry == nullptr) {
        text.append(key);
        return;
    }

    if (entry->is_string()) {
        const std::string& pattern = entry->get_ref<const std::string&>();
        appendFormatted(text, pseudo ? translatePseudo(pattern) : pattern, arguments);
        return;
    }

    // A rule that the app added may change the texts of the catalog while it runs, so the entry it picks a form of is kept until the text is written.
    std::optional<core::Json> kept;
    if (!pluralRules.empty()) {
        kept = *entry;
        entry = &*kept;
    }

    // The rules of the language the text comes from pick the form, a `zero` form always takes a count of 0, and a form the entry lacks falls back to `other`.
    std::string_view form = "other";
    if (const std::optional<double> count = findCount(arguments)) {
        const double value = *count;
        const core::Variant* ordinal = findArgument(arguments, "ordinal");
        const bool ranks = ordinal != nullptr && ordinal->getKind() == core::Variant::Kind::Boolean && ordinal->getBool();
        const PluralRuleClient::Category category = ranks ? selectOrdinal(*entryLanguage, value) : selectPlural(*entryLanguage, value);
        if (value == 0.0 && !ranks && entry->contains("zero")) {
            form = "zero";
        } else if (entry->contains(core::EnumNames<PluralRuleClient::Category>::name(category))) {
            form = core::EnumNames<PluralRuleClient::Category>::name(category);
        }
    }

    const std::string& pattern = entry->at(form).get_ref<const std::string&>();
    appendFormatted(text, pseudo ? translatePseudo(pattern) : pattern, arguments);
}

std::optional<std::string> Catalog::findBestMatch(std::string_view tag) const {
    const std::optional<std::size_t> found = LanguageTag::findBestMatch(LanguageTag::normalize(tag), languages);
    if (!found) {
        return std::nullopt;
    }

    return languages[*found];
}

std::string Catalog::normalizeTag(std::string_view tag) {
    return LanguageTag::normalize(tag);
}

} // namespace haylen::localization
