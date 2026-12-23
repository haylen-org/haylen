#include "ui/editing/CodeTyping.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace haylen::ui {

std::optional<char> CodeTyping::findCloser(char opener) noexcept {
    switch (opener) {
    case '(':
        return ')';
    case '[':
        return ']';
    case '{':
        return '}';
    case '"':
    case '\'':
    case '`':
        return opener;
    default:
        return std::nullopt;
    }
}

bool CodeTyping::isCloser(char character) noexcept {
    return character == ')' || character == ']' || character == '}' || character == '"' || character == '\'' || character == '`';
}

bool CodeTyping::isWordCharacter(char character) noexcept {
    const auto byte = static_cast<unsigned char>(character);
    return std::isalnum(byte) != 0 || character == '_' || byte >= 0x80U;
}

std::string CodeTyping::getIndentUnit(const Options& options) {
    return options.indentWidth == 0 ? std::string("\t") : std::string(options.indentWidth, ' ');
}

char CodeTyping::getCharacterBefore(const text::Document& document, std::size_t offset) {
    const std::size_t lineStart = document.getLineStart(document.getLineOf(offset));
    return offset > lineStart ? document.getText(offset - 1, offset).front() : '\n';
}

char CodeTyping::getCharacterAfter(const text::Document& document, std::size_t offset) {
    const std::size_t lineEnd = document.getLineEnd(document.getLineOf(offset));
    return offset < lineEnd ? document.getText(offset, offset + 1).front() : '\n';
}

std::optional<CodeTyping::Edit> CodeTyping::type(const text::Document& document, const text::Selection& selection, char32_t typed, const Options& options) {
    if (typed > 0x7FU) {
        return std::nullopt;
    }

    const auto character = static_cast<char>(typed);
    const bool structural = character == '\n' || character == '\t';
    if (!structural && !(options.pairs && (findCloser(character) || isCloser(character)))) {
        return std::nullopt;
    }

    // A character that needs no edit of its own at any range types as plain text, so typing stays one plain step of undo.
    std::vector<Piece> pieces;
    bool special = structural;
    for (const text::Selection::Range& range : selection.getRanges()) {
        if (character == '\n') {
            pieces.push_back(typeNewLine(document, range, options));
            continue;
        }

        if (character == '\t') {
            pieces.push_back(typeTab(document, range, options));
            continue;
        }

        std::optional<Piece> pair = typePair(document, range, character);
        special = special || pair.has_value();
        pieces.push_back(pair ? std::move(*pair) : Piece{.changes = {{.from = range.getFrom(), .to = range.getTo(), .text = std::string(1, character)}}, .place = Piece::Place::Inside, .caret = 1});
    }

    if (!special) {
        return std::nullopt;
    }

    return assemble(document, selection, std::move(pieces));
}

// The new line takes the indentation of the line it breaks, one level more after an opening bracket, and between a bracket and its closer the closer moves to a line of its own at the indentation of the first.
CodeTyping::Piece CodeTyping::typeNewLine(const text::Document& document, const text::Selection::Range& range, const Options& options) {
    const std::size_t lineStart = document.getLineStart(document.getLineOf(range.getFrom()));
    const std::string before = document.getText(lineStart, range.getFrom());
    const std::size_t spaceEnd = before.find_first_not_of(" \t");
    const std::string indent = before.substr(0, spaceEnd == std::string::npos ? before.size() : spaceEnd);

    const std::size_t lastSolid = before.find_last_not_of(" \t");
    const char last = lastSolid == std::string::npos ? '\0' : before[lastSolid];
    const std::optional<char> closer = last == '"' || last == '\'' || last == '`' ? std::nullopt : findCloser(last);
    if (!closer) {
        return {.changes = {{.from = range.getFrom(), .to = range.getTo(), .text = "\n" + indent}}, .place = Piece::Place::Inside, .caret = 1 + indent.size()};
    }

    const std::string inner = indent + getIndentUnit(options);
    if (getCharacterAfter(document, range.getTo()) == *closer) {
        return {.changes = {{.from = range.getFrom(), .to = range.getTo(), .text = "\n" + inner + "\n" + indent}}, .place = Piece::Place::Inside, .caret = 1 + inner.size()};
    }

    return {.changes = {{.from = range.getFrom(), .to = range.getTo(), .text = "\n" + inner}}, .place = Piece::Place::Inside, .caret = 1 + inner.size()};
}

// A caret moves to the next stop of the indentation, and a range over several lines indents each of them, keeping the range over them.
CodeTyping::Piece CodeTyping::typeTab(const text::Document& document, const text::Selection::Range& range, const Options& options) {
    const std::size_t firstLine = document.getLineOf(range.getFrom());
    const std::size_t lastLine = document.getLineOf(range.getTo());
    if (firstLine == lastLine) {
        const std::size_t column = text::Selection::getColumn(document, range.getFrom(), std::max<std::size_t>(options.indentWidth, 1));
        const std::string unit = options.indentWidth == 0 ? std::string("\t") : std::string(options.indentWidth - column % options.indentWidth, ' ');
        return {.changes = {{.from = range.getFrom(), .to = range.getTo(), .text = unit}}, .place = Piece::Place::Inside, .caret = unit.size()};
    }

    Piece piece{.place = Piece::Place::Map};
    const std::string unit = getIndentUnit(options);
    const bool endsAtLineStart = range.getTo() == document.getLineStart(lastLine);
    const std::size_t indentedLast = endsAtLineStart ? lastLine - 1 : lastLine;
    for (std::size_t line = firstLine; line <= indentedLast; ++line) {
        const std::size_t start = document.getLineStart(line);
        piece.changes.push_back({.from = start, .to = start, .text = unit});
    }

    return piece;
}

// A bracket or a quote types its pair around selected text, or around the caret where nothing that would join it follows, and a closer that stands after a caret is typed over. A quote after a letter, such as an apostrophe in a word, types alone.
std::optional<CodeTyping::Piece> CodeTyping::typePair(const text::Document& document, const text::Selection::Range& range, char typed) {
    const std::optional<char> closer = findCloser(typed);
    if (range.empty()) {
        const char after = getCharacterAfter(document, range.head);
        if (isCloser(typed) && after == typed) {
            return Piece{.place = Piece::Place::Skip, .caret = 1};
        }

        if (!closer || !isOpenAt(getCharacterBefore(document, range.head), after, typed)) {
            return std::nullopt;
        }

        return Piece{.changes = {{.from = range.head, .to = range.head, .text = std::string{typed, *closer}}}, .place = Piece::Place::Inside, .caret = 1};
    }

    if (!closer) {
        return std::nullopt;
    }

    return Piece{.changes = {{.from = range.getFrom(), .to = range.getFrom(), .text = std::string(1, typed)}, {.from = range.getTo(), .to = range.getTo(), .text = std::string(1, *closer)}}, .place = Piece::Place::Wrap};
}

// A pair closes itself only where nothing that would join it follows the caret, and a quote never after a letter, such as an apostrophe in a word, or after another quote.
bool CodeTyping::isOpenAt(char before, char after, char typed) noexcept {
    const bool open = after == '\n' || after == ' ' || after == '\t' || (isCloser(after) && after != typed) || after == ',' || after == ';';
    const bool quote = findCloser(typed) == typed;
    return open && !(quote && (isWordCharacter(before) || before == typed));
}

// The code point stands just before the caret, so a new line indents as typing it there would have, a closer that stood after it is removed, as typing over it would have kept one, and an opener gains its closer.
std::optional<CodeTyping::Edit> CodeTyping::follow(const text::Document& document, const text::Selection& selection, char32_t typed, const Options& options) {
    const text::Selection::Range& range = selection.getMain();
    if (typed > 0x7FU || selection.size() != 1 || !range.empty() || range.head == 0) {
        return std::nullopt;
    }

    const auto character = static_cast<char>(typed);
    const std::size_t at = range.head - 1;
    if (character == '\n') {
        Piece piece = typeNewLine(document, {.anchor = at, .head = range.head}, options);
        if (piece.changes.front().text == "\n") {
            return std::nullopt;
        }

        return assemble(document, text::Selection({{.anchor = at, .head = range.head}}), {std::move(piece)});
    }

    if (!options.pairs) {
        return std::nullopt;
    }

    const char after = getCharacterAfter(document, range.head);
    if (isCloser(character) && after == character) {
        return Edit{.changes = {{.from = range.head, .to = range.head + 1, .text = {}}}, .after = selection};
    }

    const std::optional<char> closer = findCloser(character);
    if (!closer || !isOpenAt(getCharacterBefore(document, at), after, character)) {
        return std::nullopt;
    }

    return Edit{.changes = {{.from = range.head, .to = range.head, .text = std::string(1, *closer)}}, .after = selection};
}

std::optional<CodeTyping::Edit> CodeTyping::erasePair(const text::Document& document, const text::Selection& selection, const Options& options) {
    if (!options.pairs) {
        return std::nullopt;
    }

    std::vector<Piece> pieces;
    for (const text::Selection::Range& range : selection.getRanges()) {
        if (!range.empty()) {
            return std::nullopt;
        }

        const std::optional<char> closer = findCloser(getCharacterBefore(document, range.head));
        if (!closer || getCharacterAfter(document, range.head) != *closer) {
            return std::nullopt;
        }

        // The pairs of two carets that share a quote, such as those inside three quotes in a row, are no pairs of their own.
        if (!pieces.empty() && pieces.back().changes.front().to > range.head - 1) {
            return std::nullopt;
        }

        pieces.push_back({.changes = {{.from = range.head - 1, .to = range.head + 1, .text = {}}}, .place = Piece::Place::Inside, .caret = 0});
    }

    return assemble(document, selection, std::move(pieces));
}

// Two ranges on one line that both indent it indent it once.
CodeTyping::Edit CodeTyping::assemble(const text::Document& document, const text::Selection& selection, std::vector<Piece> pieces) {
    std::vector<text::ChangeSet::Change> changes;
    for (const Piece& piece : pieces) {
        for (const text::ChangeSet::Change& change : piece.changes) {
            const bool repeated = !changes.empty() && change.from == change.to && changes.back().from == change.from && changes.back().to == change.to && changes.back().text == change.text;
            if (!repeated) {
                changes.push_back(change);
            }
        }
    }

    std::ranges::stable_sort(changes, {}, &text::ChangeSet::Change::from);
    const text::ChangeSet set(document.size(), changes);
    const std::vector<text::Selection::Range>& ranges = selection.getRanges();
    std::vector<text::Selection::Range> placed;
    placed.reserve(ranges.size());
    for (std::size_t index = 0; index < ranges.size(); ++index) {
        const text::Selection::Range& range = ranges[index];
        const Piece& piece = pieces[index];
        switch (piece.place) {
        case Piece::Place::Map:
            placed.push_back({.anchor = set.map(range.anchor), .head = set.map(range.head)});
            break;
        case Piece::Place::Inside: {
            const std::size_t at = set.map(piece.changes.front().from, text::ChangeSet::Side::Before) + piece.caret;
            placed.push_back({.anchor = at, .head = at});
            break;
        }
        case Piece::Place::Skip: {
            const std::size_t at = set.map(range.head) + piece.caret;
            placed.push_back({.anchor = at, .head = at});
            break;
        }
        case Piece::Place::Wrap: {
            const std::size_t from = set.map(range.getFrom(), text::ChangeSet::Side::After);
            const std::size_t to = set.map(range.getTo(), text::ChangeSet::Side::Before);
            const bool forward = range.anchor <= range.head;
            placed.push_back({.anchor = forward ? from : to, .head = forward ? to : from});
            break;
        }
        }
    }

    return {.changes = std::move(changes), .after = text::Selection(std::move(placed), selection.getMainIndex())};
}

} // namespace haylen::ui
