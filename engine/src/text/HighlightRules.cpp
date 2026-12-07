#include "haylen/text/HighlightRules.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/JsonValidator.hpp"

namespace haylen::text {

const std::array<std::string_view, 3> HighlightRules::kBuiltInNames{"lua", "json", "shader"};

HighlightRules HighlightRules::parse(std::string_view text, std::string_view file) {
    const core::Json rules = core::JsonValidator::parse(text, file, 8);
    return fromJson(rules, std::format("the highlight rules \"{}\"", file));
}

// Regions name the regions they contain, which may come later in the list, so the names resolve once every region is read.
HighlightRules HighlightRules::fromJson(const core::Json& rules, std::string_view subject) {
    HighlightRules result;
    Reader reader{.rules = result, .subject = std::string(subject)};
    core::JsonValidator::requireKnownKeys(rules, {"name", "identifiers", "keywords", "numbers", "calls", "operators", "punctuation", "regions"}, reader.subject);

    const auto name = rules.find("name");
    if (name == rules.end()) {
        throw std::invalid_argument(std::format("The key \"name\" of {} is missing. Give the rules the name of their language.", subject));
    }

    result.name = reader.readText(*name, std::format("The key \"name\" of {}", subject), 64);
    result.punctuation.fill(-1);
    reader.readIdentifiers(rules.value("identifiers", core::Json::object()));
    if (const auto keywords = rules.find("keywords"); keywords != rules.end()) {
        reader.readKeywords(*keywords);
    }

    if (const auto numbers = rules.find("numbers"); numbers != rules.end()) {
        result.numberToken = reader.readToken(*numbers, std::format("The key \"numbers\" of {}", subject));
    }

    if (const auto calls = rules.find("calls"); calls != rules.end()) {
        result.callToken = reader.readToken(*calls, std::format("The key \"calls\" of {}", subject));
    }

    if (const auto operators = rules.find("operators"); operators != rules.end()) {
        reader.readOperators(*operators);
    }

    if (const auto punctuation = rules.find("punctuation"); punctuation != rules.end()) {
        reader.readPunctuation(*punctuation);
    }

    if (const auto regions = rules.find("regions"); regions != rules.end()) {
        reader.readRegions(*regions);
    }

    return result;
}

HighlightRules HighlightRules::getBuiltIn(std::string_view name) {
    const auto found = std::ranges::find(kBuiltInNames, name);
    if (found == kBuiltInNames.end()) {
        throw std::invalid_argument(std::format("There are no built-in highlight rules named \"{}\". Use \"lua\", \"json\" or \"shader\", or give rules of your own.", name));
    }

    std::span<const std::uint8_t> file;
    if (name == "lua") {
        file = core::EmbeddedFiles::getLuaHighlightRules();
    } else if (name == "json") {
        file = core::EmbeddedFiles::getJsonHighlightRules();
    } else {
        file = core::EmbeddedFiles::getShaderHighlightRules();
    }

    const std::string_view text(reinterpret_cast<const char*>(file.data()), file.size());
    return parse(text, std::format("{}.json", name));
}

const std::string& HighlightRules::getName() const noexcept {
    return name;
}

std::span<const std::string> HighlightRules::getTokens() const noexcept {
    return tokens;
}

std::optional<std::uint32_t> HighlightRules::findToken(std::string_view token) const {
    const auto found = std::ranges::find(tokens, token);
    if (found == tokens.end()) {
        return std::nullopt;
    }

    return static_cast<std::uint32_t>(std::distance(tokens.begin(), found));
}

std::span<const HighlightRules::Region> HighlightRules::getRegions() const noexcept {
    return regions;
}

std::optional<std::uint32_t> HighlightRules::findKeyword(std::string_view word) const {
    const auto found = keywords.find(word);
    if (found == keywords.end()) {
        return std::nullopt;
    }

    return found->second;
}

std::optional<std::uint32_t> HighlightRules::getNumberToken() const noexcept {
    return numberToken;
}

std::optional<std::uint32_t> HighlightRules::getCallToken() const noexcept {
    return callToken;
}

std::optional<std::uint32_t> HighlightRules::getPunctuationToken(char character) const noexcept {
    const auto code = static_cast<unsigned char>(character);
    if (code >= punctuation.size() || punctuation[code] < 0) {
        return std::nullopt;
    }

    return static_cast<std::uint32_t>(punctuation[code]);
}

std::optional<std::pair<std::size_t, std::uint32_t>> HighlightRules::matchOperator(std::string_view text) const noexcept {
    for (const auto& [symbol, token] : operators) {
        if (text.starts_with(symbol)) {
            return std::pair{symbol.size(), token};
        }
    }

    return std::nullopt;
}

bool HighlightRules::isIdentifierStart(unsigned char character) const noexcept {
    return character >= identifierStarts.size() || identifierStarts[character];
}

bool HighlightRules::isIdentifierPart(unsigned char character) const noexcept {
    return character >= identifierParts.size() || identifierParts[character];
}

// A token joins the list the first time a rule names it.
std::uint32_t HighlightRules::Reader::readToken(const core::Json& value, const std::string& where) {
    const std::string token = readText(value, where, 64);
    if (const std::optional<std::uint32_t> known = rules.findToken(token)) {
        return *known;
    }

    if (rules.tokens.size() == kMaxTokens) {
        throw std::invalid_argument(std::format("There are more than {} tokens in {}. Use fewer kinds of tokens.", kMaxTokens, subject));
    }

    rules.tokens.push_back(token);
    return static_cast<std::uint32_t>(rules.tokens.size() - 1);
}

std::string HighlightRules::Reader::readText(const core::Json& value, const std::string& where, std::size_t maxLength) const {
    if (!value.is_string()) {
        throw std::invalid_argument(std::format("{} must be a text.", where));
    }

    const std::string& text = value.get_ref<const std::string&>();
    if (text.empty() || text.size() > maxLength) {
        throw std::invalid_argument(std::format("{} must be a text of 1 to {} bytes.", where, maxLength));
    }

    return text;
}

char HighlightRules::Reader::readCharacter(const core::Json& value, const std::string& where) const {
    const std::string text = readText(value, where, 1);
    if (static_cast<unsigned char>(text.front()) >= 128) {
        throw std::invalid_argument(std::format("{} must be one character of ASCII.", where));
    }

    return text.front();
}

// The level character splits the delimiter into the text before its run and the text after it.
HighlightRules::Delimiter HighlightRules::Reader::readDelimiter(const core::Json& value, const std::string& where, char level) const {
    const std::string text = readText(value, where, kMaxDelimiter);
    const std::size_t run = level == '\0' ? std::string::npos : text.find(level);
    if (run == std::string::npos) {
        return {.prefix = text, .suffix = {}};
    }

    if (text.find(level, run + 1) != std::string::npos || run == 0) {
        throw std::invalid_argument(std::format("{} must hold the level character \"{}\" once, after at least one other character.", where, level));
    }

    return {.prefix = text.substr(0, run), .suffix = text.substr(run + 1), .repeats = true};
}

void HighlightRules::Reader::readIdentifiers(const core::Json& value) {
    const std::string where = std::format("The key \"identifiers\" of {}", subject);
    core::JsonValidator::requireKnownKeys(value, {"start", "part"}, where);
    for (unsigned char character = 0; character < 128; ++character) {
        const bool letter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
        const bool digit = character >= '0' && character <= '9';
        rules.identifierStarts[character] = letter;
        rules.identifierParts[character] = letter || digit;
    }

    const std::string start = value.contains("start") ? readText(value["start"], std::format("The key \"identifiers.start\" of {}", subject), 32) : "_";
    const std::string part = value.contains("part") ? readText(value["part"], std::format("The key \"identifiers.part\" of {}", subject), 32) : "_";
    for (const char character : start) {
        const auto code = static_cast<unsigned char>(character);
        if (code < 128) {
            rules.identifierStarts[code] = true;
            rules.identifierParts[code] = true;
        }
    }

    for (const char character : part) {
        const auto code = static_cast<unsigned char>(character);
        if (code < 128) {
            rules.identifierParts[code] = true;
        }
    }
}

void HighlightRules::Reader::readKeywords(const core::Json& value) {
    const std::string where = std::format("The key \"keywords\" of {}", subject);
    if (!value.is_object()) {
        throw std::invalid_argument(std::format("{} must map each token to its list of words.", where));
    }

    for (const auto& [token, words] : value.items()) {
        const std::string list = std::format("The words of the token \"{}\" in {}", token, subject);
        if (!words.is_array()) {
            throw std::invalid_argument(std::format("{} must be a list.", list));
        }

        const std::uint32_t number = readToken(core::Json(token), where);
        for (const core::Json& word : words) {
            if (rules.keywords.size() == kMaxWords) {
                throw std::invalid_argument(std::format("{} holds more than {} words. Use fewer keywords.", where, kMaxWords));
            }

            rules.keywords.insert_or_assign(readText(word, list, 64), number);
        }
    }
}

void HighlightRules::Reader::readOperators(const core::Json& value) {
    const std::string where = std::format("The key \"operators\" of {}", subject);
    core::JsonValidator::requireKnownKeys(value, {"token", "list"}, where);
    if (!value.contains("token") || !value.contains("list") || !value["list"].is_array()) {
        throw std::invalid_argument(std::format("{} must have a \"token\" and a \"list\" of operators.", where));
    }

    const std::uint32_t token = readToken(value["token"], std::format("The key \"operators.token\" of {}", subject));
    for (const core::Json& symbol : value["list"]) {
        if (rules.operators.size() == kMaxWords) {
            throw std::invalid_argument(std::format("{} holds more than {} operators.", where, kMaxWords));
        }

        rules.operators.emplace_back(readText(symbol, std::format("Each item of the key \"operators.list\" of {}", subject), kMaxDelimiter), token);
    }

    std::ranges::stable_sort(rules.operators, std::ranges::greater{}, [](const auto& entry) { return entry.first.size(); });
}

void HighlightRules::Reader::readPunctuation(const core::Json& value) {
    const std::string where = std::format("The key \"punctuation\" of {}", subject);
    core::JsonValidator::requireKnownKeys(value, {"token", "characters"}, where);
    if (!value.contains("token") || !value.contains("characters")) {
        throw std::invalid_argument(std::format("{} must have a \"token\" and its \"characters\".", where));
    }

    const std::uint32_t token = readToken(value["token"], std::format("The key \"punctuation.token\" of {}", subject));
    for (const char character : readText(value["characters"], std::format("The key \"punctuation.characters\" of {}", subject), 128)) {
        const auto code = static_cast<unsigned char>(character);
        if (code >= 128) {
            throw std::invalid_argument(std::format("{} must hold characters of ASCII only.", where));
        }

        rules.punctuation[code] = static_cast<std::int16_t>(token);
    }
}

void HighlightRules::Reader::readRegions(const core::Json& value) {
    if (!value.is_array() || value.size() > kMaxRegions) {
        throw std::invalid_argument(std::format("The key \"regions\" of {} must be a list of at most {} regions.", subject, kMaxRegions));
    }

    std::vector<std::vector<std::string>> contained;
    for (std::size_t index = 0; index < value.size(); ++index) {
        readRegion(value[index], index + 1, contained);
    }

    for (std::size_t index = 0; index < rules.regions.size(); ++index) {
        for (const std::string& inner : contained[index]) {
            const auto found = std::ranges::find(rules.regions, inner, &Region::name);
            if (found == rules.regions.end()) {
                throw std::invalid_argument(std::format("Region {} of {} contains the region \"{}\", which the rules do not have.", index + 1, subject, inner));
            }

            rules.regions[index].contains.push_back(static_cast<std::uint32_t>(std::distance(rules.regions.begin(), found)));
        }
    }
}

void HighlightRules::Reader::readRegion(const core::Json& value, std::size_t number, std::vector<std::vector<std::string>>& contained) {
    const std::string owner = std::format("region {} of {}", number, subject);
    const std::string title = std::format("Region {} of {}", number, subject);
    core::JsonValidator::requireKnownKeys(value, {"name", "token", "begin", "end", "level", "escape", "escapeToken", "multiline", "root", "contains", "followedBy"}, owner);
    if (!value.contains("name") || !value.contains("token") || !value.contains("begin")) {
        throw std::invalid_argument(std::format("{} must have a \"name\", a \"token\" and a \"begin\".", title));
    }

    Region region;
    region.name = readText(value["name"], keyOf("name", owner), 64);
    if (std::ranges::find(rules.regions, region.name, &Region::name) != rules.regions.end()) {
        throw std::invalid_argument(std::format("{} repeats the name \"{}\" of an earlier region.", title, region.name));
    }

    region.token = readToken(value["token"], keyOf("token", owner));
    if (value.contains("level")) {
        region.level = readCharacter(value["level"], keyOf("level", owner));
    }

    region.begin = readDelimiter(value["begin"], keyOf("begin", owner), region.level);
    region.endsWithLine = !value.contains("end");
    if (!region.endsWithLine) {
        region.end = readDelimiter(value["end"], keyOf("end", owner), region.level);
    }

    const bool endRepeats = !region.endsWithLine && region.end.repeats;
    if (region.begin.repeats != endRepeats) {
        throw std::invalid_argument(std::format("{} must hold the level character in both \"begin\" and \"end\", or in neither.", title));
    }

    if (value.contains("escape")) {
        region.escape = readCharacter(value["escape"], keyOf("escape", owner));
    }

    if (value.contains("escapeToken")) {
        region.escapeToken = readToken(value["escapeToken"], keyOf("escapeToken", owner));
    }

    for (const char* flag : {"multiline", "root"}) {
        if (value.contains(flag) && !value[flag].is_boolean()) {
            throw std::invalid_argument(std::format("{} must be true or false.", keyOf(flag, owner)));
        }
    }

    region.multiline = value.value("multiline", true) && !region.endsWithLine;
    region.root = value.value("root", true);

    std::vector<std::string> inner;
    if (value.contains("contains")) {
        if (!value["contains"].is_array() || value["contains"].size() > kMaxRegions) {
            throw std::invalid_argument(std::format("{} must be a list of at most {} names of regions.", keyOf("contains", owner), kMaxRegions));
        }

        for (const core::Json& entry : value["contains"]) {
            inner.push_back(readText(entry, std::format("Each item of the key \"contains\" of {}", owner), 64));
        }
    }

    if (value.contains("followedBy")) {
        const core::Json& follow = value["followedBy"];
        core::JsonValidator::requireKnownKeys(follow, {"text", "token"}, keyOf("followedBy", owner));
        if (!follow.contains("text") || !follow.contains("token")) {
            throw std::invalid_argument(std::format("{} must have a \"text\" and a \"token\".", keyOf("followedBy", owner)));
        }

        region.followedBy = readText(follow["text"], keyOf("followedBy.text", owner), kMaxDelimiter);
        region.followedToken = readToken(follow["token"], keyOf("followedBy.token", owner));
    }

    rules.regions.push_back(std::move(region));
    contained.push_back(std::move(inner));
}

std::string HighlightRules::Reader::keyOf(std::string_view key, const std::string& owner) {
    return std::format("The key \"{}\" of {}", key, owner);
}

} // namespace haylen::text
