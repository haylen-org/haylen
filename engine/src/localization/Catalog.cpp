#include "haylen/localization/Catalog.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <utility>

#include "haylen/localization/LanguageTag.hpp"
#include "haylen/localization/PluralRules.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::localization {

bool Catalog::isPlural(const core::Json& value) {
    if (!value.is_object() || !value.contains("other")) {
        return false;
    }

    for (const auto& [form, text] : value.items()) {
        if (!core::EnumNames<PluralRules::Category>::fromName(form) || !text.is_string()) {
            return false;
        }
    }

    return true;
}

// The depth is that of the entry, from 1 for the keys of the table itself, and the bound keeps a file that nests without end from exhausting the stack.
void Catalog::flatten(const std::string& path, const core::Json& value, std::size_t depth, Table& entries) {
    if (depth > kMaxDepth) {
        throw std::invalid_argument("The localization entry \"" + path + "\" nests deeper than " + std::to_string(kMaxDepth) + " levels.");
    }

    if (value.is_string() || isPlural(value)) {
        entries[path] = value;
        return;
    }

    if (!value.is_object()) {
        throw std::invalid_argument("The localization entry \"" + path + "\" must be text, a plural form or a group of entries.");
    }

    for (const auto& [key, child] : value.items()) {
        flatten(path + "." + key, child, depth + 1, entries);
    }
}

void Catalog::appendArgument(std::string& text, const core::Json& value) {
    if (value.is_string()) {
        text.append(value.get_ref<const std::string&>());
        return;
    }

    if (value.is_number_float()) {
        const double number = value.get<double>();
        if (std::trunc(number) == number && std::abs(number) < 1e15) {
            std::array<char, kWholeNumberSize> written{};
            const std::to_chars_result end = std::to_chars(written.data(), written.data() + written.size(), static_cast<long long>(number));
            text.append(written.data(), end.ptr);
            return;
        }
    }

    text.append(value.dump());
}

void Catalog::checkArguments(const core::Json& arguments) {
    if (!arguments.is_object()) {
        throw std::invalid_argument("Localization arguments must be a JSON object.");
    }
}

std::string Catalog::format(std::string_view pattern, const core::Json& arguments) {
    checkArguments(arguments);
    std::string result;
    appendFormatted(result, pattern, arguments);
    return result;
}

void Catalog::appendFormatted(std::string& text, std::string_view pattern, const core::Json& arguments) {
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
        const auto argument = arguments.find(name);
        if (argument != arguments.end()) {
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

std::optional<text::Direction> Catalog::read(const std::string& tag, const core::Json& table, Table& entries) {
    if (!table.is_object()) {
        throw std::invalid_argument("The localization table of \"" + tag + "\" must be a JSON object.");
    }

    std::optional<text::Direction> direction;
    if (const auto declared = table.find(kDirectionKey); declared != table.end()) {
        direction = declared->is_string() ? core::EnumNames<text::Direction>::fromName(declared->get<std::string>()) : std::nullopt;
        if (!direction || *direction == text::Direction::Auto) {
            throw std::invalid_argument("The \"@direction\" of the localization table of \"" + tag + "\" must be \"leftToRight\" or \"rightToLeft\".");
        }
    }

    for (const auto& [key, value] : table.items()) {
        if (key != kDirectionKey) {
            flatten(key, value, 1, entries);
        }
    }

    return direction;
}

void Catalog::add(const std::string& name, const core::Json& table) {
    if (name.empty()) {
        throw std::invalid_argument("A localization table needs a language.");
    }

    const std::string tag = LanguageTag::normalize(name);
    Table entries = tables.contains(tag) ? tables.find(tag)->second : Table{};
    const std::optional<text::Direction> direction = read(tag, table, entries);
    tables[tag] = std::move(entries);

    if (direction) {
        directions.insert_or_assign(tag, *direction);
    }

    if (std::ranges::find(languages, tag) == languages.end()) {
        languages.push_back(tag);
    }

    if (fallback.empty()) {
        fallback = tag;
    }

    resolveLanguage();
}

void Catalog::setLayer(std::uint64_t layer, const std::string& name, const core::Json& table) {
    if (name.empty()) {
        throw std::invalid_argument("A localization table needs a language.");
    }

    const std::string tag = LanguageTag::normalize(name);
    Table entries;
    const std::optional<text::Direction> direction = read(tag, table, entries);

    auto place = std::ranges::lower_bound(layers, layer, {}, &Layer::number);
    if (place == layers.end() || place->number != layer) {
        place = layers.insert(place, Layer{.number = layer, .tables = {}});
    }

    place->tables.insert_or_assign(tag, std::move(entries));
    if (direction) {
        directions.insert_or_assign(tag, *direction);
    }
}

void Catalog::removeLayer(std::uint64_t layer) {
    std::erase_if(layers, [layer](const Layer& candidate) { return candidate.number == layer; });
}

void Catalog::requireLanguage(std::string_view name) const {
    if (!tables.contains(name)) {
        throw std::invalid_argument("No localization table was added for \"" + std::string(name) + "\".");
    }
}

void Catalog::resolveLanguage() {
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
    const auto found = directions.find(tag);
    return found != directions.end() ? found->second : text::Direction::LeftToRight;
}

// The layers lie over the tables that `add` merged, the highest first, in the current language and then in the fallback language.
std::pair<const core::Json*, const std::string*> Catalog::find(std::string_view key) const {
    for (const std::string* candidate : {&language, &fallback}) {
        for (const Layer& layer : std::views::reverse(layers)) {
            if (const core::Json* entry = findEntry(layer.tables, *candidate, key)) {
                return {entry, candidate};
            }
        }

        if (const core::Json* entry = findEntry(tables, *candidate, key)) {
            return {entry, candidate};
        }
    }

    return {nullptr, nullptr};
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

std::string Catalog::getText(std::string_view key, const core::Json& arguments) const {
    std::string text;
    appendText(text, key, arguments);
    return text;
}

void Catalog::appendText(std::string& text, std::string_view key, const core::Json& arguments) const {
    checkArguments(arguments);
    const auto [entry, entryLanguage] = find(key);
    if (entry == nullptr) {
        text.append(key);
        return;
    }

    if (entry->is_string()) {
        const std::string& pattern = entry->get_ref<const std::string&>();
        appendFormatted(text, pseudo ? translatePseudo(pattern) : pattern, arguments);
        return;
    }

    // The rules of the language the text comes from pick the form, a `zero` form always takes a count of 0, and a form the entry lacks falls back to `other`.
    std::string_view form = "other";
    const auto count = arguments.find("count");
    if (count != arguments.end() && count->is_number()) {
        const double value = count->get<double>();
        const auto ordinal = arguments.find("ordinal");
        const bool ranks = ordinal != arguments.end() && ordinal->is_boolean() && ordinal->get<bool>();
        const PluralRules::Category category = ranks ? PluralRules::selectOrdinal(*entryLanguage, value) : PluralRules::select(*entryLanguage, value);
        if (value == 0.0 && !ranks && entry->contains("zero")) {
            form = "zero";
        } else if (entry->contains(core::EnumNames<PluralRules::Category>::name(category))) {
            form = core::EnumNames<PluralRules::Category>::name(category);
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
