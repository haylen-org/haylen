#include "haylen/text/RuleHighlighter.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace haylen::text {

RuleHighlighter::RuleHighlighter(std::shared_ptr<const HighlightRules> highlightRules, const Document& text) : rules(std::move(highlightRules)) {
    if (!rules) {
        throw std::invalid_argument("A highlighter needs highlight rules.");
    }

    states.push_back({});
    reset(text);
}

RuleHighlighter::RuleHighlighter(std::shared_ptr<const HighlightRules> highlightRules, Buffer& text) : RuleHighlighter(std::move(highlightRules), text.getDocument()) {
    // clang-format off
    connection = core::ScopedConnection(text.changed.connect([this, &text](const Buffer::Change& change) {
        edit(change.transaction.changes, text.getDocument());
    }));
    // clang-format on
}

const HighlightRules& RuleHighlighter::getRules() const noexcept {
    return *rules;
}

const Document& RuleHighlighter::getDocument() const noexcept {
    return document;
}

const RangeSet& RuleHighlighter::getTokens() const noexcept {
    return tokens;
}

// A line that ends in the state it ended in before, past the lines that the edits touched, leaves the lines after it as they were, up to the next stretch that waits.
bool RuleHighlighter::update(std::chrono::nanoseconds budget) {
    const auto start = std::chrono::steady_clock::now();
    const std::size_t lineCount = endStates.size();
    std::size_t highlighted = 0;
    while (!waiting.empty()) {
        if (highlighted > 0 && highlighted % kLinesPerCheck == 0 && std::chrono::steady_clock::now() - start >= budget) {
            return false;
        }

        const std::size_t line = waiting.front().first;
        const std::size_t begin = document.getLineStart(line);
        const std::size_t next = line + 1 < lineCount ? document.getLineStart(line + 1) : document.size() + 1;
        lineText.clear();
        document.appendText(begin, document.getLineEnd(line), lineText);
        lineTokens.clear();

        const std::uint32_t entry = line == 0 ? kRoot : endStates[line - 1];
        const std::uint32_t exit = highlightLine(lineText, begin, entry);
        tokens.replace(begin, next, lineTokens);

        const bool settled = line >= waiting.front().stop && endStates[line] == exit;
        endStates[line] = exit;
        ++highlighted;
        if (settled || line + 1 == lineCount) {
            waiting.erase(waiting.begin());
            continue;
        }

        waiting.front().first = line + 1;
        joinWaiting();
    }

    return true;
}

bool RuleHighlighter::isDone() const noexcept {
    return waiting.empty();
}

bool RuleHighlighter::isRegionOpen(std::size_t line) const noexcept {
    return line < endStates.size() && endStates[line] != kRoot && endStates[line] != kUnknown;
}

void RuleHighlighter::findTokens(std::size_t line, std::vector<RangeSet::Range>& found) const {
    const std::size_t begin = document.getLineStart(line);
    const std::size_t end = line + 1 < document.getLineCount() ? document.getLineStart(line + 1) : document.size() + 1;
    tokens.findStarting(begin, end, found);
}

// The lines from the first changed line to the last one become a stretch of unknown state that waits, and the stretches that waited before move with the lines around them, so typing in a long text never sends the highlighter back over the lines it did.
void RuleHighlighter::edit(const ChangeSet& changes, const Document& after) {
    if (changes.empty()) {
        return;
    }

    tokens.map(changes);
    const std::vector<ChangeSet::Change>& list = changes.getChanges();
    const std::size_t firstLine = document.getLineOf(list.front().from);
    const std::size_t lastBefore = document.getLineOf(list.back().to);
    const std::size_t lastAfter = after.getLineOf(changes.map(list.back().to, ChangeSet::Side::After));
    document = after;

    const auto first = endStates.begin() + static_cast<std::ptrdiff_t>(firstLine);
    endStates.erase(first, first + static_cast<std::ptrdiff_t>(lastBefore - firstLine + 1));
    endStates.insert(endStates.begin() + static_cast<std::ptrdiff_t>(firstLine), lastAfter - firstLine + 1, kUnknown);
    for (Waiting& stretch : waiting) {
        stretch.first = mapLine(stretch.first, firstLine, lastBefore, lastAfter);
        stretch.stop = mapLine(stretch.stop, firstLine, lastBefore, lastAfter);
    }

    const auto place = std::ranges::upper_bound(waiting, firstLine, {}, &Waiting::first);
    waiting.insert(place, {.first = firstLine, .stop = lastAfter});
    joinWaiting();
}

void RuleHighlighter::joinWaiting() {
    std::size_t kept = 0;
    for (std::size_t index = 1; index < waiting.size(); ++index) {
        if (waiting[index].first <= std::max(waiting[kept].first, waiting[kept].stop)) {
            waiting[kept].stop = std::max(waiting[kept].stop, waiting[index].stop);
        } else {
            waiting[++kept] = waiting[index];
        }
    }

    waiting.resize(std::min(waiting.size(), kept + 1));
}

void RuleHighlighter::reset(const Document& text) {
    document = text;
    tokens.clear();
    const std::size_t lineCount = document.getLineCount();
    endStates.assign(lineCount, kUnknown);
    waiting.assign(1, {.first = 0, .stop = lineCount - 1});
}

// A line after the lines that the edit touched moves with them, and a line among them goes to the first of them.
std::size_t RuleHighlighter::mapLine(std::size_t line, std::size_t firstLine, std::size_t lastBefore, std::size_t lastAfter) noexcept {
    if (line > lastBefore) {
        return line - lastBefore + lastAfter;
    }

    return std::min(line, firstLine);
}

std::size_t RuleHighlighter::getCharacterEnd(std::string_view line, std::size_t index) noexcept {
    std::size_t end = index + 1;
    while (end < line.size() && (static_cast<unsigned char>(line[end]) & 0xC0U) == 0x80U) {
        ++end;
    }

    return end;
}

// Regions that end with their line, or that may not span lines, close at its end.
std::uint32_t RuleHighlighter::highlightLine(std::string_view line, std::size_t offset, std::uint32_t state) {
    regionTokens = 0;
    std::size_t position = 0;
    while (position < line.size()) {
        position = state == kRoot ? scanRoot(line, position, offset, state) : scanRegion(line, position, offset, state);
    }

    while (state != kRoot && !rules->getRegions()[states[state].region].multiline) {
        state = states[state].parent;
    }

    return state;
}

std::size_t RuleHighlighter::scanRoot(std::string_view line, std::size_t position, std::size_t offset, std::uint32_t& state) {
    const char character = line[position];
    if (character == ' ' || character == '\t' || character == '\r') {
        return position + 1;
    }

    const std::string_view rest = line.substr(position);
    const std::span<const HighlightRules::Region> regions = rules->getRegions();
    for (std::uint32_t index = 0; index < regions.size(); ++index) {
        const HighlightRules::Region& region = regions[index];
        const std::optional<Match> begin = region.root ? matchBegin(region, rest) : std::nullopt;
        if (begin) {
            regionTokens = lineTokens.size();
            emit(offset + position, offset + position + begin->length, region.token);
            state = enter(state, index, begin->level);
            return position + begin->length;
        }
    }

    const auto code = static_cast<unsigned char>(character);
    const bool digit = code >= '0' && code <= '9';
    const bool fraction = character == '.' && rest.size() > 1 && rest[1] >= '0' && rest[1] <= '9';
    if (rules->getNumberToken() && (digit || fraction)) {
        std::size_t end = position + 1;
        while (end < line.size()) {
            const char next = line[end];
            const bool part = rules->isIdentifierPart(static_cast<unsigned char>(next)) || (next == '.' && (end + 1 >= line.size() || line[end + 1] != '.'));
            const bool sign = (next == '+' || next == '-') && (line[end - 1] == 'e' || line[end - 1] == 'E' || line[end - 1] == 'p' || line[end - 1] == 'P');
            if (!part && !sign) {
                break;
            }

            ++end;
        }

        emit(offset + position, offset + end, *rules->getNumberToken());
        return end;
    }

    if (rules->isIdentifierStart(code)) {
        std::size_t end = position + 1;
        while (end < line.size() && rules->isIdentifierPart(static_cast<unsigned char>(line[end]))) {
            ++end;
        }

        if (const std::optional<std::uint32_t> keyword = rules->findKeyword(line.substr(position, end - position))) {
            emit(offset + position, offset + end, *keyword);
            return end;
        }

        std::size_t after = end;
        while (after < line.size() && (line[after] == ' ' || line[after] == '\t')) {
            ++after;
        }

        if (rules->getCallToken() && after < line.size() && line[after] == '(') {
            emit(offset + position, offset + end, *rules->getCallToken());
        }

        return end;
    }

    if (const auto symbol = rules->matchOperator(rest)) {
        emit(offset + position, offset + position + symbol->first, symbol->second);
        return position + symbol->first;
    }

    if (const std::optional<std::uint32_t> punctuation = rules->getPunctuationToken(character)) {
        emit(offset + position, offset + position + 1, *punctuation);
    }

    return position + 1;
}

// Inside a region, an escape takes the character after it, the end closes the region, and a region that it may hold opens inside it.
std::size_t RuleHighlighter::scanRegion(std::string_view line, std::size_t position, std::size_t offset, std::uint32_t& state) {
    const State current = states[state];
    const std::span<const HighlightRules::Region> regions = rules->getRegions();
    const HighlightRules::Region& region = regions[current.region];
    std::size_t segment = position;
    std::size_t index = position;
    while (index < line.size()) {
        if (region.escape != '\0' && line[index] == region.escape) {
            const std::size_t escaped = index + 1 < line.size() ? getCharacterEnd(line, index + 1) : line.size();
            if (region.escapeToken) {
                emit(offset + segment, offset + index, region.token);
                emit(offset + index, offset + escaped, *region.escapeToken);
                segment = escaped;
            }

            index = escaped;
            continue;
        }

        const std::string_view rest = line.substr(index);
        const std::optional<std::size_t> end = region.endsWithLine ? std::nullopt : matchEnd(region, rest, current.level);
        if (end) {
            const std::size_t closed = index + *end;
            emit(offset + segment, offset + closed, region.token);
            state = current.parent;
            std::size_t after = closed;
            while (after < line.size() && (line[after] == ' ' || line[after] == '\t')) {
                ++after;
            }

            if (!region.followedBy.empty() && line.substr(after).starts_with(region.followedBy)) {
                for (std::size_t token = regionTokens; token < lineTokens.size(); ++token) {
                    if (lineTokens[token].value == region.token) {
                        lineTokens[token].value = region.followedToken;
                    }
                }
            }

            regionTokens = lineTokens.size();
            return closed;
        }

        for (const std::uint32_t inner : region.contains) {
            const std::optional<Match> begin = current.depth < kMaxDepth ? matchBegin(regions[inner], rest) : std::nullopt;
            if (begin) {
                emit(offset + segment, offset + index, region.token);
                regionTokens = lineTokens.size();
                emit(offset + index, offset + index + begin->length, regions[inner].token);
                state = enter(state, inner, begin->level);
                return index + begin->length;
            }
        }

        ++index;
    }

    emit(offset + segment, offset + line.size(), region.token);
    return line.size();
}

// States are interned, so two lines that end inside the same regions end in the same state and compare by their number.
std::uint32_t RuleHighlighter::enter(std::uint32_t parent, std::uint32_t region, std::uint32_t level) {
    const std::uint64_t key = (static_cast<std::uint64_t>(parent) << 32U) | (static_cast<std::uint64_t>(region) << 16U) | level;
    const auto found = stateIds.find(key);
    if (found != stateIds.end()) {
        return found->second;
    }

    const auto id = static_cast<std::uint32_t>(states.size());
    states.push_back({.parent = parent, .region = region, .level = level, .depth = states[parent].depth + 1});
    stateIds.emplace(key, id);
    return id;
}

std::optional<RuleHighlighter::Match> RuleHighlighter::matchBegin(const HighlightRules::Region& region, std::string_view text) const noexcept {
    const HighlightRules::Delimiter& begin = region.begin;
    if (!text.starts_with(begin.prefix)) {
        return std::nullopt;
    }

    if (!begin.repeats) {
        return Match{.length = begin.prefix.size()};
    }

    std::size_t run = 0;
    while (begin.prefix.size() + run < text.size() && text[begin.prefix.size() + run] == region.level && run <= HighlightRules::kMaxLevel) {
        ++run;
    }

    if (run > HighlightRules::kMaxLevel || !text.substr(begin.prefix.size() + run).starts_with(begin.suffix)) {
        return std::nullopt;
    }

    return Match{.length = begin.prefix.size() + run + begin.suffix.size(), .level = static_cast<std::uint32_t>(run)};
}

std::optional<std::size_t> RuleHighlighter::matchEnd(const HighlightRules::Region& region, std::string_view text, std::uint32_t level) const noexcept {
    const HighlightRules::Delimiter& end = region.end;
    if (!text.starts_with(end.prefix)) {
        return std::nullopt;
    }

    if (!end.repeats) {
        return end.prefix.size();
    }

    const std::size_t runEnd = end.prefix.size() + level;
    if (text.size() < runEnd) {
        return std::nullopt;
    }

    for (std::size_t index = end.prefix.size(); index < runEnd; ++index) {
        if (text[index] != region.level) {
            return std::nullopt;
        }
    }

    if (!text.substr(runEnd).starts_with(end.suffix)) {
        return std::nullopt;
    }

    return runEnd + end.suffix.size();
}

// The tokens of the region that is open join the token before them when it has the same value and touches them.
void RuleHighlighter::emit(std::size_t from, std::size_t to, std::uint32_t token) {
    if (from >= to) {
        return;
    }

    if (lineTokens.size() > regionTokens && lineTokens.back().value == token && lineTokens.back().to == from) {
        lineTokens.back().to = to;
        return;
    }

    lineTokens.push_back({.from = from, .to = to, .value = token});
}

} // namespace haylen::text
