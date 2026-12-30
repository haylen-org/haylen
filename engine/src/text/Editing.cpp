#include "text/Editing.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/Segmenter.hpp"
#include "text/ShownText.hpp"

namespace haylen::text {

bool Editing::reset(std::string_view value) {
    const std::string prepared = prepare(value, std::nullopt);
    if (document.size() == prepared.size() && document.getText() == prepared) {
        return false;
    }

    document = Document(prepared);
    ++textRevision;
    selection = Selection::cursor(document.size());
    forgetHistory();
    dragUnit = Unit::Character;
    return true;
}

// The kept history holds a composition that still runs as the step that it is so far.
Editing::State Editing::save() const {
    State state{.document = document, .selection = selection, .history = history};
    if (composing) {
        state.history.endComposition();
    }

    return state;
}

void Editing::restore(State value) {
    document = std::move(value.document);
    ++textRevision;
    selection = std::move(value.selection);
    history = std::move(value.history);
    history.setOptions(historyOptions);
    composing = false;
    typedEnd.reset();
    dragUnit = Unit::Character;
}

void Editing::setHistoryOptions(const History::Options& value) {
    history.setOptions(value);
    historyOptions = value;
}

void Editing::forgetHistory() {
    setComposing(false);
    history.clear();
    typedEnd.reset();
}

void Editing::setComposing(bool value) {
    if (value == composing) {
        return;
    }

    composing = value;
    if (composing) {
        history.beginComposition();
    } else {
        history.endComposition();
    }
}

Editing::Result Editing::insert(std::string_view value, double time) {
    return write(value, Transaction::Kind::Typing, time);
}

// The text replaces every range, and the room that the limit leaves is shared out from the first range on.
Editing::Result Editing::write(std::string_view value, Transaction::Kind kind, double time) {
    setComposing(false);
    std::vector<ChangeSet::Change> changes;
    std::size_t room = 0;
    if (options.maxLength != 0) {
        const std::size_t total = document.count(Document::Unit::CodePoint);
        std::size_t selected = 0;
        for (const Selection::Range& range : selection.getRanges()) {
            selected += toCodePoints(document, range.getTo()) - toCodePoints(document, range.getFrom());
        }

        room = total - selected >= options.maxLength ? 0 : options.maxLength - (total - selected);
    }

    for (const Selection::Range& range : selection.getRanges()) {
        std::string piece = prepare(value, options.maxLength == 0 ? std::nullopt : std::optional(room));
        if (options.maxLength != 0) {
            room -= core::Utf8::countCodePoints(piece);
        }

        if (piece.empty() && range.empty()) {
            continue;
        }

        changes.push_back({.from = range.getFrom(), .to = range.getTo(), .text = std::move(piece)});
    }

    if (changes.empty()) {
        return {};
    }

    ChangeSet set(document.size(), std::move(changes));
    std::vector<Selection::Range> carets;
    for (const Selection::Range& range : selection.getRanges()) {
        const std::size_t head = set.map(range.getTo(), ChangeSet::Side::After);
        carets.push_back({.anchor = head, .head = head});
    }

    Selection after(std::move(carets), selection.getMainIndex());
    return commit(std::move(set), std::move(after), kind, time);
}

Editing::Result Editing::run(Command command, bool extend, const Surroundings& surroundings) {
    switch (command) {
    case Command::DeleteBackward:
    case Command::DeleteForward:
    case Command::DeleteWordBackward:
    case Command::DeleteWordForward:
    case Command::DeleteLineBackward:
        return erase(command, surroundings.time);
    case Command::SelectAll:
        return place(Selection({{.anchor = 0, .head = document.size()}}));
    case Command::Cut:
        return copy(true, surroundings.time);
    case Command::Copy:
        return copy(false, surroundings.time);
    case Command::Paste:
        return surroundings.clipboard.empty() ? Result{} : write(surroundings.clipboard, Transaction::Kind::Pasting, surroundings.time);
    case Command::Undo:
        return travel(true);
    case Command::Redo:
        return travel(false);
    default:
        return move(command, extend, surroundings);
    }
}

Editing::Result Editing::replace(std::size_t from, std::size_t to, std::string_view value, const Selection& after, Transaction::Kind kind, double time) {
    if (from > to || to > document.size() || !document.isBoundary(from) || !document.isBoundary(to)) {
        throw std::invalid_argument("A replaced range of a text field must lie inside its text, from the start of a character to the start of a character.");
    }

    std::vector<ChangeSet::Change> changes;
    if (from != to || !value.empty()) {
        changes.push_back({.from = from, .to = to, .text = std::string(value)});
    }

    return replace(std::move(changes), after, kind, time);
}

Editing::Result Editing::replace(std::vector<ChangeSet::Change> changes, const Selection& after, Transaction::Kind kind, double time) {
    setComposing(false);
    std::size_t reached = 0;
    for (ChangeSet::Change& change : changes) {
        if (change.from < reached || change.from > change.to || change.to > document.size() || !document.isBoundary(change.from) || !document.isBoundary(change.to)) {
            throw std::invalid_argument("The replaced ranges of a text field must lie inside its text in order and apart, each from the start of a character to the start of a character.");
        }

        reached = change.to;
        change.text = prepare(change.text, std::nullopt);
    }

    ChangeSet set(document.size(), std::move(changes));
    const Document next = set.apply(document);
    if (!after.fits(next)) {
        throw std::invalid_argument("The selection after an edit of a text field must lie inside its text, on the starts of characters.");
    }

    return commit(std::move(set), after, kind, time);
}

Editing::Result Editing::take(std::string_view value, std::size_t selectionStart, std::size_t selectionEnd, double time) {
    return take(value, selectionStart, selectionEnd, EditingWindow(0, document.size()), time);
}

// The selection of the platform counts the code points of the text it reports, which lands on the text the field keeps once the limit cut it, and the text outside the window stays as it is.
Editing::Result Editing::take(std::string_view value, std::size_t selectionStart, std::size_t selectionEnd, const EditingWindow& window, double time) {
    using TextUnit = Document::Unit;
    const std::size_t inside = document.convert(window.getEnd(), TextUnit::Byte, TextUnit::CodePoint) - document.convert(window.getBegin(), TextUnit::Byte, TextUnit::CodePoint);
    const std::size_t outside = document.count(TextUnit::CodePoint) - inside;
    const std::optional<std::size_t> room = options.maxLength != 0 ? std::optional(options.maxLength > outside ? options.maxLength - outside : 0) : std::nullopt;
    const std::string prepared = prepare(value, room);
    const std::size_t length = core::Utf8::countCodePoints(prepared);
    const std::size_t anchor = window.getBegin() + core::Utf8::getOffset(prepared, std::min(countTaken(value, selectionStart), length));
    const std::size_t head = window.getBegin() + core::Utf8::getOffset(prepared, std::min(countTaken(value, selectionEnd), length));
    Selection after({{.anchor = anchor, .head = head}});

    const ChangeSet::Change change = window.diff(document, prepared);
    if (change.from == change.to && change.text.empty()) {
        // The platform reports a selection without its direction and without a side of a wrap, so a selection whose end stands where the person started it goes backward, and a caret that stays keeps the side it stands on.
        const Selection::Range& main = selection.getMain();
        const bool backward = anchor != head && head == main.anchor;
        const bool stays = selection.size() == 1 && main.getFrom() == std::min(anchor, head) && main.getTo() == std::max(anchor, head);
        if (stays) {
            return {};
        }

        // A caret that comes after its text, at the end of what the last edit typed there, completes that edit and moves nowhere.
        if (anchor == head && typedEnd == head) {
            selection = std::move(after);
            history.completeLast(selection);
            return {.selectionChanged = true};
        }

        return place(backward ? Selection({{.anchor = head, .head = anchor}}) : std::move(after));
    }

    const Transaction::Kind kind = change.text.empty() ? Transaction::Kind::Deleting : Transaction::Kind::Typing;
    Result result = commit(ChangeSet(document.size(), {change}), std::move(after), kind, time);
    typedEnd = change.from + change.text.size();
    return result;
}

Editing::Result Editing::select(const Selection& value) {
    if (!value.fits(document)) {
        throw std::invalid_argument("A selection of a text field must lie inside its text, on the starts of characters.");
    }

    return place(value);
}

Editing::Result Editing::press(CaretPlace target, int clicks, bool extend) {
    const std::size_t at = std::min(target.position, document.size());
    if (clicks >= 3) {
        const std::size_t line = document.getLineOf(at);
        const std::size_t begin = options.multiline ? document.getLineStart(line) : 0;
        const std::size_t end = options.multiline ? document.getLineEnd(line) : document.size();
        dragUnit = Unit::Line;
        dragOrigin = {begin, end};
        return place(Selection({{.anchor = begin, .head = end}}));
    }

    if (clicks == 2) {
        const auto [begin, end] = findWord(document, at);
        dragUnit = Unit::Word;
        dragOrigin = {begin, end};
        return place(Selection({{.anchor = begin, .head = end}}));
    }

    dragUnit = Unit::Character;
    const std::size_t anchor = extend ? selection.getMain().anchor : at;
    dragOrigin = {anchor, anchor};
    return place(Selection({{.anchor = anchor, .head = at, .endsRow = target.endsRow}}));
}

// A drag by words or lines keeps the unit that the press selected and grows it to the whole unit under the pointer, on whichever side of it the pointer goes.
Editing::Result Editing::drag(CaretPlace target) {
    const std::size_t at = std::min(target.position, document.size());
    std::pair<std::size_t, std::size_t> reached{at, at};
    if (dragUnit == Unit::Word) {
        reached = findWord(document, at);
    } else if (dragUnit == Unit::Line && options.multiline) {
        const std::size_t line = document.getLineOf(at);
        reached = {document.getLineStart(line), document.getLineEnd(line)};
    } else if (dragUnit == Unit::Line) {
        reached = {0, document.size()};
    }

    const bool endsRow = dragUnit == Unit::Character && target.endsRow;
    if (reached.first < dragOrigin.first) {
        return place(Selection({{.anchor = dragOrigin.second, .head = reached.first, .endsRow = endsRow}}));
    }

    return place(Selection({{.anchor = dragOrigin.first, .head = std::max(reached.second, dragOrigin.second), .endsRow = endsRow}}));
}

// A word is a run of characters that are no space and no punctuation of any script, so a dot, a curly quote or an ideographic full stop ends a word as a space does.
bool Editing::isWordCharacter(char32_t codePoint) noexcept {
    return !Segmenter::isSpace(codePoint) && codePoint != U'\n' && !Segmenter::isPunctuation(codePoint);
}

// An apostrophe between two letters belongs to their word, as in "don't", as the word boundaries of Unicode have it.
bool Editing::isInWord(CharacterWalk& walk, const Document& content, std::size_t position) {
    const char32_t codePoint = content.getCodePoint(position);
    if (codePoint != U'\'' && codePoint != U'\U00002019') {
        return isWordCharacter(codePoint);
    }

    const std::size_t next = walk.step(position, true);
    return position > 0 && next < content.size() && isWordCharacter(content.getCodePoint(walk.step(position, false))) && isWordCharacter(content.getCodePoint(next));
}

std::pair<std::size_t, std::size_t> Editing::findWord(const Document& content, std::size_t position) {
    CharacterWalk walk(content);
    std::size_t begin = std::min(position, content.size());
    std::size_t end = begin;
    while (begin > 0) {
        const std::size_t previous = walk.step(begin, false);
        if (!isInWord(walk, content, previous)) {
            break;
        }

        begin = previous;
    }

    while (end < content.size() && isInWord(walk, content, end)) {
        end = walk.step(end, true);
    }

    return {begin, end};
}

std::size_t Editing::stepCharacter(const Document& content, std::size_t position, bool forward) {
    return CharacterWalk(content).step(position, forward);
}

// A character is a grapheme cluster, a letter with its marks or a whole emoji, found among the clusters of its line, and a line feed is one character.
std::size_t Editing::CharacterWalk::step(std::size_t position, bool forward) {
    const bool inside = !bounds.empty() && position >= bounds.front() && position <= bounds.back();
    if (!inside) {
        enterLine(position);
    }

    if (forward && position >= bounds.back()) {
        return std::min(position + 1, content.size());
    }

    if (!forward && position <= bounds.front()) {
        return position == 0 ? 0 : position - 1;
    }

    return forward ? *std::ranges::upper_bound(bounds, position) : *std::prev(std::ranges::lower_bound(bounds, position));
}

void Editing::CharacterWalk::enterLine(std::size_t position) {
    const std::size_t line = content.getLineOf(position);
    const std::string text = content.getLine(line);
    std::vector<bool> starts;
    Segmenter().findGraphemeStarts(core::Utf8::decode(text), starts);

    const std::size_t lineStart = content.getLineStart(line);
    bounds.clear();
    std::size_t offset = 0;
    for (const bool startsCharacter : starts) {
        if (startsCharacter) {
            bounds.push_back(lineStart + offset);
        }

        static_cast<void>(core::Utf8::decode(text, offset));
    }

    bounds.push_back(lineStart + text.size());
}

// Backward moves reach the start of the word before the position. Forward moves reach the end of the next word on Apple platforms and the start of the word after it elsewhere.
std::size_t Editing::stepWord(const Document& content, std::size_t position, bool forward, bool toWordEnd) {
    CharacterWalk walk(content);
    std::size_t at = position;
    if (forward) {
        at = skipForward(walk, content, at, !toWordEnd);
        return skipForward(walk, content, at, toWordEnd);
    }

    for (const bool word : {false, true}) {
        while (at > 0) {
            const std::size_t previous = walk.step(at, false);
            if (isInWord(walk, content, previous) != word) {
                break;
            }

            at = previous;
        }
    }

    return at;
}

std::size_t Editing::skipForward(CharacterWalk& walk, const Document& content, std::size_t position, bool word) {
    std::size_t at = position;
    while (at < content.size() && isInWord(walk, content, at) == word) {
        at = walk.step(at, true);
    }

    return at;
}

std::size_t Editing::toBytes(const Document& content, std::size_t codePoint) {
    const std::size_t clamped = std::min(codePoint, content.count(Document::Unit::CodePoint));
    return content.convert(clamped, Document::Unit::CodePoint, Document::Unit::Byte);
}

std::size_t Editing::toCodePoints(const Document& content, std::size_t offset) {
    return content.convert(offset, Document::Unit::Byte, Document::Unit::CodePoint);
}

CaretPlace Editing::toView(CaretPlace target) const {
    return {.position = toCodePoints(document, target.position), .endsRow = target.endsRow};
}

CaretPlace Editing::fromView(CaretPlace target) const {
    return {.position = toBytes(document, target.position), .endsRow = target.endsRow};
}

std::string Editing::prepare(std::string_view value, std::optional<std::size_t> room) {
    std::string prepared;
    prepared.reserve(value.size());
    std::size_t kept = 0;
    std::size_t offset = 0;
    while (offset < value.size() && (!room || kept < *room)) {
        char32_t codePoint = core::Utf8::decode(value, offset);
        if (codePoint == U'\r' && offset < value.size() && value[offset] == '\n') {
            ++offset;
        }

        if (codePoint == U'\r' || codePoint == U'\n') {
            codePoint = options.multiline ? U'\n' : U' ';
        }

        if (!takes(codePoint)) {
            core::Utf8::append(refused, codePoint);
            continue;
        }

        core::Utf8::append(prepared, codePoint);
        ++kept;
    }

    return prepared;
}

// A field of many lines always takes its line breaks.
bool Editing::takes(char32_t codePoint) const noexcept {
    const bool breaks = codePoint == U'\r' || codePoint == U'\n';
    return !options.allowed || (breaks && options.multiline) || options.allowed->contains(breaks ? U' ' : codePoint);
}

std::size_t Editing::countTaken(std::string_view value, std::size_t codePoints) const {
    if (!options.allowed) {
        return codePoints;
    }

    std::size_t count = 0;
    std::size_t offset = 0;
    for (std::size_t passed = 0; passed < codePoints && offset < value.size(); ++passed) {
        if (takes(core::Utf8::decode(value, offset))) {
            ++count;
        }
    }

    return count;
}

// Without a view every line is one row.
CaretPlace Editing::moveToEdge(CaretPlace head, Command command, const ShownText* view) const {
    const bool toSide = command == Command::MoveRowLeft || command == Command::MoveRowRight;
    if (view != nullptr && toSide) {
        const CaretPlace start = view->getRowEdge(toView(head), false);
        const CaretPlace end = view->getRowEdge(toView(head), true);
        const bool startsLeft = view->getCaretBox(start).x <= view->getCaretBox(end).x;
        return fromView(startsLeft == (command == Command::MoveRowLeft) ? start : end);
    }

    const bool toEnd = command == Command::MoveLineEnd || command == Command::MoveRowRight || command == Command::MoveEnd;
    const bool toRow = command == Command::MoveHome || command == Command::MoveEnd;
    if (view != nullptr && toRow) {
        const CaretPlace edge = fromView(view->getRowEdge(toView(head), toEnd));
        if (edge != head) {
            return edge;
        }
    }

    if (!options.multiline) {
        return {.position = toEnd ? document.size() : 0};
    }

    const std::size_t line = document.getLineOf(head.position);
    return {.position = toEnd ? document.getLineEnd(line) : document.getLineStart(line)};
}

CaretPlace Editing::moveHead(const Selection::Range& range, Command command, const Surroundings& surroundings, float goal) const {
    const ShownText* view = surroundings.view;
    const CaretPlace head{.position = range.head, .endsRow = range.endsRow};
    switch (command) {
    case Command::MoveLeft:
    case Command::MoveRight:
        if (view != nullptr) {
            return fromView(view->moveAcross(toView(head), command == Command::MoveRight));
        }

        return {.position = stepCharacter(document, head.position, command == Command::MoveRight)};
    case Command::MoveUp:
    case Command::MoveDown:
        if (view != nullptr) {
            return fromView(view->moveAlong(toView(head), command == Command::MoveDown, goal));
        }

        return {.position = command == Command::MoveUp ? 0 : document.size()};
    case Command::MoveWordBackward:
    case Command::MoveWordForward:
        return {.position = stepWord(document, head.position, command == Command::MoveWordForward, true)};
    case Command::MoveLineStart:
    case Command::MoveLineEnd:
    case Command::MoveRowLeft:
    case Command::MoveRowRight:
    case Command::MoveHome:
    case Command::MoveEnd:
        return moveToEdge(head, command, view);
    case Command::MovePageUp:
    case Command::MovePageDown: {
        if (view == nullptr || surroundings.page <= 0.0F) {
            return {.position = command == Command::MovePageUp ? 0 : document.size()};
        }

        const math::Rect2D caret = view->getCaretBox(toView(head));
        const float step = command == Command::MovePageUp ? -surroundings.page : surroundings.page;
        return fromView(view->hitTest({goal, caret.getCenter().y + step}));
    }
    case Command::MoveDocumentStart:
        return {};
    default:
        return {.position = document.size()};
    }
}

std::vector<float> Editing::findGoals(const ShownText& view) const {
    if (goals && goals->selection == selection) {
        return goals->across;
    }

    std::vector<float> across;
    for (const Selection::Range& range : selection.getRanges()) {
        across.push_back(view.getCaretBox(toView({.position = range.head, .endsRow = range.endsRow})).x);
    }

    return across;
}

// A move without extending collapses a selection to the side it goes to on the first press, as every platform does, and only moves a caret.
Editing::Result Editing::move(Command command, bool extend, const Surroundings& surroundings) {
    const bool alongLines = command == Command::MoveUp || command == Command::MoveDown || command == Command::MovePageUp || command == Command::MovePageDown;
    const bool aims = alongLines && surroundings.view != nullptr;
    std::vector<float> across = aims ? findGoals(*surroundings.view) : std::vector<float>(selection.size());
    std::vector<Selection::Range> moved;
    for (const Selection::Range& range : selection.getRanges()) {
        const bool collapses = !extend && !range.empty() && (command == Command::MoveLeft || command == Command::MoveRight);
        if (collapses) {
            const std::size_t from = range.getFrom();
            const std::size_t to = range.getTo();
            const bool towardEnd = command == Command::MoveRight;
            const std::size_t edge = towardEnd ? to : from;
            moved.push_back({.anchor = edge, .head = edge});
            continue;
        }

        const CaretPlace head = moveHead(range, command, surroundings, across[moved.size()]);
        moved.push_back({.anchor = extend ? range.anchor : head.position, .head = head.position, .endsRow = head.endsRow});
    }

    Result result = place(Selection(std::move(moved), selection.getMainIndex()));
    goals.reset();

    // Carets that met became one, which starts over from where it stands.
    if (aims && across.size() == selection.size()) {
        goals = Goals{.selection = selection, .across = std::move(across)};
    }

    return result;
}

// Each range that is empty grows to the character, word or line start it deletes toward, and ranges that already select text delete what they select. Two carets in one word or line reach for the same text, which goes once.
Editing::Result Editing::erase(Command command, double time) {
    setComposing(false);
    std::vector<ChangeSet::Change> changes;
    for (const Selection::Range& range : selection.getRanges()) {
        std::size_t from = range.getFrom();
        std::size_t to = range.getTo();
        if (range.empty()) {
            switch (command) {
            case Command::DeleteBackward:
                from = stepCharacter(document, from, false);
                break;
            case Command::DeleteForward:
                to = stepCharacter(document, to, true);
                break;
            case Command::DeleteWordBackward:
                from = stepWord(document, from, false, true);
                break;
            case Command::DeleteWordForward:
                to = stepWord(document, to, true, true);
                break;
            default:
                from = options.multiline ? document.getLineStart(document.getLineOf(from)) : 0;
                break;
            }
        }

        const std::size_t erased = changes.empty() ? 0 : changes.back().to;
        from = std::max(from, erased);
        to = std::max(to, erased);
        if (from != to) {
            changes.push_back({.from = from, .to = to});
        }
    }

    if (changes.empty()) {
        return {};
    }

    ChangeSet set(document.size(), std::move(changes));
    Selection after = selection.map(set);
    std::vector<Selection::Range> carets;
    for (const Selection::Range& range : after.getRanges()) {
        carets.push_back({.anchor = range.getFrom(), .head = range.getFrom()});
    }

    const bool backward = command == Command::DeleteBackward || command == Command::DeleteWordBackward || command == Command::DeleteLineBackward;
    const Transaction::Kind kind = backward ? Transaction::Kind::Backspacing : Transaction::Kind::Deleting;
    return commit(std::move(set), Selection(std::move(carets), after.getMainIndex()), kind, time);
}

// A secret field never hands its text to the clipboard, so a cut deletes nothing there either. The ranges join in their order, one line each.
Editing::Result Editing::copy(bool cut, double time) {
    if (options.secret) {
        return {};
    }

    std::string copied;
    bool first = true;
    for (const Selection::Range& range : selection.getRanges()) {
        if (range.empty()) {
            continue;
        }

        if (!first) {
            copied += '\n';
        }

        document.appendText(range.getFrom(), range.getTo(), copied);
        first = false;
    }

    if (first) {
        return {};
    }

    Result result;
    if (cut) {
        setComposing(false);
        std::vector<ChangeSet::Change> changes;
        for (const Selection::Range& range : selection.getRanges()) {
            if (!range.empty()) {
                changes.push_back({.from = range.getFrom(), .to = range.getTo()});
            }
        }

        ChangeSet set(document.size(), std::move(changes));
        Selection after = selection.map(set);
        result = commit(std::move(set), std::move(after), Transaction::Kind::Command, time);
    }

    result.copied = std::move(copied);
    return result;
}

// A composition that still runs goes whole with the undo. A step that is not there leaves the text and the composition as they are.
Editing::Result Editing::travel(bool undo) {
    if (undo ? !history.canUndo() : !history.canRedo()) {
        return {};
    }

    setComposing(false);
    const std::optional<Transaction> step = undo ? history.undo(document) : history.redo(document);
    if (!step) {
        return {};
    }

    document = step->changes.apply(document);
    ++textRevision;
    selection = step->selectionAfter;
    typedEnd.reset();
    return {.textChanged = true, .selectionChanged = true, .changes = step->changes};
}

Editing::Result Editing::commit(ChangeSet changes, Selection after, Transaction::Kind kind, double time) {
    const Document before = document;
    document = changes.apply(document);
    history.add({.changes = changes, .selectionBefore = selection, .selectionAfter = after, .kind = kind, .time = time}, before);

    const bool moved = after != selection;
    selection = std::move(after);
    typedEnd.reset();
    dragUnit = Unit::Character;
    const bool textChanged = !changes.empty();
    if (textChanged) {
        ++textRevision;
    }

    return {.textChanged = textChanged, .selectionChanged = moved, .changes = std::move(changes)};
}

Editing::Result Editing::place(Selection value) {
    if (value == selection) {
        return {};
    }

    selection = std::move(value);
    typedEnd.reset();
    history.breakGroup();
    return {.selectionChanged = true};
}

} // namespace haylen::text
