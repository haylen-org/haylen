#include "haylen/text/Search.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/core/Utf8.hpp"
#include "text/CaseFolding.hpp"

namespace haylen::text {

bool Search::findAll(const Document& document, std::string_view query, const Options& options, std::vector<Match>& found, std::size_t begin, std::size_t end, std::size_t limit) {
    const std::size_t stop = std::min(end, document.size());
    requireRange(document, query, begin, stop);
    const std::size_t before = found.size();
    if (limit == 0) {
        return true;
    }

    const std::size_t wanted = before + std::min(limit, std::numeric_limits<std::size_t>::max() - before);
    Matcher matcher(query, options);
    std::optional<char32_t> previous;
    if (begin > 0) {
        std::size_t character = begin - 1;
        while (!document.isBoundary(character)) {
            --character;
        }

        previous = document.getCodePoint(character);
    }

    matcher.start(begin, previous);
    document.visitChunks(begin, stop, [&](std::string_view piece) { matcher.readPiece(piece, found, wanted); });
    const std::optional<char32_t> after = stop < document.size() ? std::optional(document.getCodePoint(stop)) : std::nullopt;
    matcher.finish(after, found, wanted);
    return found.size() == wanted;
}

std::optional<Search::Match> Search::findNext(const Document& document, std::string_view query, std::size_t position, const Options& options, bool wrap) {
    std::vector<Match> found;
    findAll(document, query, options, found, position, document.size(), 1);
    if (found.empty() && wrap) {
        findAll(document, query, options, found, 0, document.size(), 1);
    }

    if (found.empty()) {
        return std::nullopt;
    }

    return found.front();
}

std::optional<Search::Match> Search::findPrevious(const Document& document, std::string_view query, std::size_t position, const Options& options, bool wrap) {
    std::vector<Match> found;
    findAll(document, query, options, found, 0, position);
    if (found.empty() && wrap) {
        findAll(document, query, options, found, 0, document.size());
    }

    if (found.empty()) {
        return std::nullopt;
    }

    return found.back();
}

void Search::requireRange(const Document& document, std::string_view query, std::size_t begin, std::size_t end) {
    if (query.empty() || !core::Utf8::isValid(query)) {
        throw std::invalid_argument("A search needs a text of valid UTF-8 that is not empty.");
    }

    if (begin > end || !document.isBoundary(begin) || !document.isBoundary(end)) {
        throw std::invalid_argument(std::format("The range of a search from {} to {} must lie inside the text of {} bytes and on the start of characters.", begin, end, document.size()));
    }
}

// The failure of each prefix of the pattern is the length of its longest proper prefix that is also its suffix.
Search::Matcher::Matcher(std::string_view query, const Options& options) : settings(options) {
    std::size_t index = 0;
    while (index < query.size()) {
        pattern.push_back(normalize(core::Utf8::decode(query, index)));
    }

    failure.assign(pattern.size(), 0);
    std::size_t length = 0;
    for (std::size_t position = 1; position < pattern.size(); ++position) {
        while (length > 0 && pattern[position] != pattern[length]) {
            length = failure[length - 1];
        }

        if (pattern[position] == pattern[length]) {
            ++length;
        }

        failure[position] = length;
    }

    recent.resize(pattern.size() + 1);
}

void Search::Matcher::start(std::size_t position, std::optional<char32_t> before) noexcept {
    offset = position;
    previous = before;
}

void Search::Matcher::readPiece(std::string_view piece, std::vector<Match>& found, std::size_t limit) {
    std::size_t index = 0;
    while (index < piece.size() && found.size() < limit) {
        recent[count % recent.size()] = {.codePoint = 0, .offset = offset + index};
        const char32_t codePoint = core::Utf8::decode(piece, index);
        read(codePoint, offset + index, found, limit);
    }

    offset += piece.size();
}

void Search::Matcher::finish(std::optional<char32_t> after, std::vector<Match>& found, std::size_t limit) {
    if (pending && !isWordCharacter(after) && found.size() < limit) {
        found.push_back(*pending);
    }

    pending.reset();
}

// A match of whole words waits for the character after it, and a match that counts ends the matches that overlap it.
void Search::Matcher::read(char32_t codePoint, std::size_t next, std::vector<Match>& found, std::size_t limit) {
    if (pending) {
        if (!isWordCharacter(codePoint)) {
            found.push_back(*pending);
            state = 0;
        }

        pending.reset();
        if (found.size() == limit) {
            return;
        }
    }

    Symbol& symbol = recent[count % recent.size()];
    symbol.codePoint = codePoint;
    ++count;

    const char32_t folded = normalize(codePoint);
    while (state > 0 && pattern[state] != folded) {
        state = failure[state - 1];
    }

    if (pattern[state] == folded) {
        ++state;
    }

    if (state < pattern.size()) {
        return;
    }

    const std::size_t first = count - pattern.size();
    const Match match{.from = recent[first % recent.size()].offset, .to = next};
    const std::optional<char32_t> before = first == 0 ? previous : std::optional(recent[(first - 1) % recent.size()].codePoint);
    state = failure[pattern.size() - 1];
    if (!settings.wholeWord) {
        found.push_back(match);
        state = 0;
        return;
    }

    if (!isWordCharacter(before)) {
        pending = match;
    }
}

char32_t Search::Matcher::normalize(char32_t codePoint) const noexcept {
    return settings.matchCase ? codePoint : CaseFolding::fold(codePoint);
}

// Letters and digits of every script count as parts of words, so every character outside ASCII does, except the spaces and the punctuation of Latin-1, of the block of general punctuation and of the block of symbols and punctuation of East Asia.
bool Search::Matcher::isWordCharacter(std::optional<char32_t> codePoint) noexcept {
    if (!codePoint) {
        return false;
    }

    const char32_t value = *codePoint;
    if (value < 0x80) {
        const bool letter = (value >= U'a' && value <= U'z') || (value >= U'A' && value <= U'Z');
        const bool digit = value >= U'0' && value <= U'9';
        return letter || digit || value == U'_';
    }

    const bool latinPunctuation = (value >= 0xA0 && value <= 0xBF) || value == 0xD7 || value == 0xF7;
    const bool generalPunctuation = value >= 0x2000 && value <= 0x206F;
    const bool eastAsianPunctuation = value >= 0x3000 && value <= 0x303F;
    return !latinPunctuation && !generalPunctuation && !eastAsianPunctuation;
}

} // namespace haylen::text
