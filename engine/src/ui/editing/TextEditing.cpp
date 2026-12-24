#include "ui/editing/TextEditing.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/Segmenter.hpp"
#include "ui/editing/ShownText.hpp"

namespace haylen::ui {

bool TextEditing::reset(std::string_view value) {
    const std::string prepared = prepare(value, std::nullopt);
    if (document.size() == prepared.size() && document.getText() == prepared) {
        return false;
    }

    document = text::Document(prepared);
    ++textRevision;
    selection = text::Selection::cursor(document.size());
    forgetHistory();
    dragUnit = Unit::Character;
    return true;
}

// The kept history holds a composition that still runs as the step that it is so far.
TextEditing::State TextEditing::save() const {
    State state{.document = document, .selection = selection, .history = history};
    if (composing) {
        state.history.endGroup();
    }

    return state;
}

void TextEditing::restore(State value) {
    document = std::move(value.document);
    ++textRevision;
    selection = std::move(value.selection);
    history = std::move(value.history);
    composing = false;
    dragUnit = Unit::Character;
}

void TextEditing::forgetHistory() noexcept {
    history.clear();
    composing = false;
}

void TextEditing::setComposing(bool value) {
    if (value == composing) {
        return;
    }

    composing = value;
    if (composing) {
        history.beginGroup();
    } else {
        history.endGroup();
    }
}

TextEditing::Result TextEditing::insert(std::string_view value, double time) {
    return write(value, text::Transaction::Kind::Typing, time);
}

// The text replaces every range, and the room that the limit leaves is shared out from the first range on.
TextEditing::Result TextEditing::write(std::string_view value, text::Transaction::Kind kind, double time) {
    setComposing(false);
    std::vector<text::ChangeSet::Change> changes;
    std::size_t room = 0;
    if (options.maxLength != 0) {
        const std::size_t total = document.count(text::Document::Unit::CodePoint);
        std::size_t selected = 0;
        for (const text::Selection::Range& range : selection.getRanges()) {
            selected += toCodePoints(document, range.getTo()) - toCodePoints(document, range.getFrom());
        }

        room = total - selected >= options.maxLength ? 0 : options.maxLength - (total - selected);
    }

    for (const text::Selection::Range& range : selection.getRanges()) {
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

    text::ChangeSet set(document.size(), std::move(changes));
    std::vector<text::Selection::Range> carets;
    for (const text::Selection::Range& range : selection.getRanges()) {
        const std::size_t head = set.map(range.getTo(), text::ChangeSet::Side::After);
        carets.push_back({.anchor = head, .head = head});
    }

    text::Selection after(std::move(carets), selection.getMainIndex());
    return commit(std::move(set), std::move(after), kind, time);
}

TextEditing::Result TextEditing::run(Command command, bool extend, const Surroundings& surroundings) {
    switch (command) {
    case Command::DeleteBackward:
    case Command::DeleteForward:
    case Command::DeleteWordBackward:
    case Command::DeleteWordForward:
    case Command::DeleteLineBackward:
        return erase(command, surroundings.time);
    case Command::SelectAll:
        return place(text::Selection({{.anchor = 0, .head = document.size()}}));
    case Command::Cut:
        return copy(true, surroundings.time);
    case Command::Copy:
        return copy(false, surroundings.time);
    case Command::Paste:
        return surroundings.clipboard.empty() ? Result{} : write(surroundings.clipboard, text::Transaction::Kind::Pasting, surroundings.time);
    case Command::Undo:
        return travel(true);
    case Command::Redo:
        return travel(false);
    default:
        return move(command, extend, surroundings);
    }
}

TextEditing::Result TextEditing::replace(std::size_t from, std::size_t to, std::string_view value, const text::Selection& after, text::Transaction::Kind kind, double time) {
    if (from > to || to > document.size() || !document.isBoundary(from) || !document.isBoundary(to)) {
        throw std::invalid_argument("A replaced range of a text field must lie inside its text, from the start of a character to the start of a character.");
    }

    std::vector<text::ChangeSet::Change> changes;
    if (from != to || !value.empty()) {
        changes.push_back({.from = from, .to = to, .text = std::string(value)});
    }

    return replace(std::move(changes), after, kind, time);
}

TextEditing::Result TextEditing::replace(std::vector<text::ChangeSet::Change> changes, const text::Selection& after, text::Transaction::Kind kind, double time) {
    setComposing(false);
    std::size_t reached = 0;
    for (text::ChangeSet::Change& change : changes) {
        if (change.from < reached || change.from > change.to || change.to > document.size() || !document.isBoundary(change.from) || !document.isBoundary(change.to)) {
            throw std::invalid_argument("The replaced ranges of a text field must lie inside its text in order and apart, each from the start of a character to the start of a character.");
        }

        reached = change.to;
        change.text = prepare(change.text, std::nullopt);
    }

    text::ChangeSet set(document.size(), std::move(changes));
    const text::Document next = set.apply(document);
    if (!after.fits(next)) {
        throw std::invalid_argument("The selection after an edit of a text field must lie inside its text, on the starts of characters.");
    }

    return commit(std::move(set), after, kind, time);
}

TextEditing::Result TextEditing::take(std::string_view value, std::size_t selectionStart, std::size_t selectionEnd, double time) {
    return take(value, selectionStart, selectionEnd, TextWindow(0, document.size()), time);
}

// The selection of the platform counts the code points of the text it reports, which lands on the text the field keeps once the limit cut it, and the text outside the window stays as it is.
TextEditing::Result TextEditing::take(std::string_view value, std::size_t selectionStart, std::size_t selectionEnd, const TextWindow& window, double time) {
    using TextUnit = text::Document::Unit;
    const std::size_t inside = document.convert(window.getEnd(), TextUnit::Byte, TextUnit::CodePoint) - document.convert(window.getBegin(), TextUnit::Byte, TextUnit::CodePoint);
    const std::size_t outside = document.count(TextUnit::CodePoint) - inside;
    const std::optional<std::size_t> room = options.maxLength != 0 ? std::optional(options.maxLength > outside ? options.maxLength - outside : 0) : std::nullopt;
    const std::string prepared = prepare(value, room);
    const std::size_t length = core::Utf8::countCodePoints(prepared);
    const std::size_t anchor = window.getBegin() + core::Utf8::getOffset(prepared, std::min(selectionStart, length));
    const std::size_t head = window.getBegin() + core::Utf8::getOffset(prepared, std::min(selectionEnd, length));
    text::Selection after({{.anchor = anchor, .head = head}});

    const text::ChangeSet::Change change = window.diff(document, prepared);
    if (change.from == change.to && change.text.empty()) {
        // The platform reports a selection without its direction and without a side of a wrap, so a selection whose end stands where the person started it goes backward, and a caret that stays keeps the side it stands on.
        const text::Selection::Range& main = selection.getMain();
        const bool backward = anchor != head && head == main.anchor;
        const bool stays = selection.size() == 1 && main.getFrom() == std::min(anchor, head) && main.getTo() == std::max(anchor, head);
        if (stays) {
            return {};
        }

        return place(backward ? text::Selection({{.anchor = head, .head = anchor}}) : std::move(after));
    }

    const text::Transaction::Kind kind = change.text.empty() ? text::Transaction::Kind::Deleting : text::Transaction::Kind::Typing;
    return commit(text::ChangeSet(document.size(), {change}), std::move(after), kind, time);
}

TextEditing::Result TextEditing::select(const text::Selection& value) {
    if (!value.fits(document)) {
        throw std::invalid_argument("A selection of a text field must lie inside its text, on the starts of characters.");
    }

    return place(value);
}

TextEditing::Result TextEditing::press(CaretPlace target, int clicks, bool extend) {
    const std::size_t at = std::min(target.position, document.size());
    if (clicks >= 3) {
        const std::size_t line = document.getLineOf(at);
        const std::size_t begin = options.multiline ? document.getLineStart(line) : 0;
        const std::size_t end = options.multiline ? document.getLineEnd(line) : document.size();
        dragUnit = Unit::Line;
        dragOrigin = {begin, end};
        return place(text::Selection({{.anchor = begin, .head = end}}));
    }

    if (clicks == 2) {
        const auto [begin, end] = findWord(document, at);
        dragUnit = Unit::Word;
        dragOrigin = {begin, end};
        return place(text::Selection({{.anchor = begin, .head = end}}));
    }

    dragUnit = Unit::Character;
    const std::size_t anchor = extend ? selection.getMain().anchor : at;
    dragOrigin = {anchor, anchor};
    return place(text::Selection({{.anchor = anchor, .head = at, .endsRow = target.endsRow}}));
}

// A drag by words or lines keeps the unit that the press selected and grows it to the whole unit under the pointer, on whichever side of it the pointer goes.
TextEditing::Result TextEditing::drag(CaretPlace target) {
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
        return place(text::Selection({{.anchor = dragOrigin.second, .head = reached.first, .endsRow = endsRow}}));
    }

    return place(text::Selection({{.anchor = dragOrigin.first, .head = std::max(reached.second, dragOrigin.second), .endsRow = endsRow}}));
}

std::span<const TextEditing::KeyBinding> TextEditing::getSharedBindings() noexcept {
    static constexpr auto kBindings = std::to_array<KeyBinding>({
        {.key = input::Key::Left, .command = Command::MoveLeft}, {.key = input::Key::Right, .command = Command::MoveRight}, {.key = input::Key::Up, .command = Command::MoveUp}, {.key = input::Key::Down, .command = Command::MoveDown}, {.key = input::Key::Left, .word = true, .command = Command::MoveWordBackward}, {.key = input::Key::Right, .word = true, .command = Command::MoveWordForward}, {.key = input::Key::Home, .command = Command::MoveHome}, {.key = input::Key::End, .command = Command::MoveEnd}, {.key = input::Key::PageUp, .command = Command::MovePageUp}, {.key = input::Key::PageDown, .command = Command::MovePageDown}, {.key = input::Key::Backspace, .command = Command::DeleteBackward}, {.key = input::Key::Delete, .command = Command::DeleteForward}, {.key = input::Key::Backspace, .word = true, .command = Command::DeleteWordBackward}, {.key = input::Key::Delete, .word = true, .command = Command::DeleteWordForward}, {.key = input::Key::A, .primary = true, .command = Command::SelectAll}, {.key = input::Key::C, .primary = true, .command = Command::Copy}, {.key = input::Key::X, .primary = true, .command = Command::Cut}, {.key = input::Key::V, .primary = true, .command = Command::Paste}, {.key = input::Key::Z, .primary = true, .shift = true, .command = Command::Redo}, {.key = input::Key::Z, .primary = true, .command = Command::Undo},
    });
    return kBindings;
}

std::span<const TextEditing::KeyBinding> TextEditing::getAppleBindings() noexcept {
    static constexpr auto kBindings = std::to_array<KeyBinding>({
        {.key = input::Key::Left, .primary = true, .command = Command::MoveRowLeft},
        {.key = input::Key::Right, .primary = true, .command = Command::MoveRowRight},
        {.key = input::Key::Up, .primary = true, .command = Command::MoveDocumentStart},
        {.key = input::Key::Down, .primary = true, .command = Command::MoveDocumentEnd},
        {.key = input::Key::Up, .word = true, .command = Command::MoveLineStart},
        {.key = input::Key::Down, .word = true, .command = Command::MoveLineEnd},
        {.key = input::Key::Backspace, .primary = true, .command = Command::DeleteLineBackward},
        {.key = input::Key::A, .control = true, .command = Command::MoveLineStart},
        {.key = input::Key::E, .control = true, .command = Command::MoveLineEnd},
    });
    return kBindings;
}

std::span<const TextEditing::KeyBinding> TextEditing::getStandardBindings() noexcept {
    static constexpr auto kBindings = std::to_array<KeyBinding>({
        {.key = input::Key::Home, .primary = true, .command = Command::MoveDocumentStart},
        {.key = input::Key::End, .primary = true, .command = Command::MoveDocumentEnd},
        {.key = input::Key::Y, .primary = true, .command = Command::Redo},
        {.key = input::Key::Delete, .shift = true, .command = Command::Cut},
        {.key = input::Key::Insert, .primary = true, .command = Command::Copy},
        {.key = input::Key::Insert, .shift = true, .command = Command::Paste},
    });
    return kBindings;
}

std::optional<TextEditing::Binding> TextEditing::findBinding(const KeyEvent& event, Keys keys) {
    if (!event.down) {
        return std::nullopt;
    }

    if (keys != Keys::Standard) {
        if (const std::optional<Binding> found = matchBinding(event, true, keys == Keys::Apple, getAppleBindings())) {
            return found;
        }
    }

    if (keys != Keys::Apple) {
        if (const std::optional<Binding> found = matchBinding(event, false, false, getStandardBindings())) {
            return found;
        }
    }

    if (keys != Keys::Standard) {
        if (const std::optional<Binding> found = matchBinding(event, true, false, getSharedBindings())) {
            return found;
        }
    }

    return keys != Keys::Apple ? matchBinding(event, false, false, getSharedBindings()) : std::nullopt;
}

TextEditing::Keys TextEditing::getKeys(platform::SystemInfo::Os os) noexcept {
    switch (os) {
    case platform::SystemInfo::Os::MacOs:
    case platform::SystemInfo::Os::Ios:
    case platform::SystemInfo::Os::IpadOs:
    case platform::SystemInfo::Os::TvOs:
        return Keys::Apple;
    case platform::SystemInfo::Os::Web:
        return Keys::Browser;
    case platform::SystemInfo::Os::Windows:
    case platform::SystemInfo::Os::Linux:
    case platform::SystemInfo::Os::Android:
    case platform::SystemInfo::Os::Port:
        return Keys::Standard;
    }

    return Keys::Standard;
}

bool TextEditing::isNativeKey(input::Key key) noexcept {
    switch (key) {
    case input::Key::Backspace:
    case input::Key::Delete:
    case input::Key::Insert:
    case input::Key::Enter:
    case input::Key::KeypadEnter:
    case input::Key::Tab:
    case input::Key::Escape:
    case input::Key::Left:
    case input::Key::Right:
    case input::Key::Up:
    case input::Key::Down:
    case input::Key::Home:
    case input::Key::End:
    case input::Key::PageUp:
    case input::Key::PageDown:
        return true;
    default:
        return key >= input::Key::A && key <= input::Key::Z;
    }
}

// On Apple platforms `primary` is Command and `word` is Option, and elsewhere both are Control. A binding takes exactly its modifiers, besides Shift, which extends the selection of a key that moves the caret.
std::optional<TextEditing::Binding> TextEditing::matchBinding(const KeyEvent& event, bool apple, bool control, std::span<const KeyBinding> table) {
    const input::KeyModifiers& held = event.modifiers;
    for (const KeyBinding& entry : table) {
        if (entry.key != event.key || (entry.shift && !held.shift) || (entry.control && !control)) {
            continue;
        }

        const bool super = apple && entry.primary;
        const bool alt = apple && entry.word;
        const bool controlled = entry.control || (!apple && (entry.primary || entry.word));
        if (held.super != super || held.alt != alt || held.control != controlled) {
            continue;
        }

        const bool moves = entry.command <= Command::MoveDocumentEnd;
        return Binding{.command = entry.command, .extend = moves && held.shift};
    }

    return std::nullopt;
}

// A word is a run of characters that are no space and no punctuation of ASCII, so a dot or a slash ends a word as a space does.
bool TextEditing::isWordCharacter(char32_t codePoint) noexcept {
    if (text::Segmenter::isSpace(codePoint) || codePoint == U'\n') {
        return false;
    }

    const bool punctuation = (codePoint >= U'!' && codePoint <= U'/') || (codePoint >= U':' && codePoint <= U'@') || (codePoint >= U'[' && codePoint <= U'`' && codePoint != U'_') || (codePoint >= U'{' && codePoint <= U'~');
    return !punctuation;
}

std::pair<std::size_t, std::size_t> TextEditing::findWord(const text::Document& content, std::size_t position) {
    std::size_t begin = std::min(position, content.size());
    std::size_t end = begin;
    while (begin > 0) {
        const std::size_t previous = stepCharacter(content, begin, false);
        if (!isWordCharacter(content.getCodePoint(previous))) {
            break;
        }

        begin = previous;
    }

    while (end < content.size() && isWordCharacter(content.getCodePoint(end))) {
        end = stepCharacter(content, end, true);
    }

    return {begin, end};
}

// A character is a grapheme cluster, a letter with its marks or a whole emoji, found among the clusters of its line, and a line feed is one character.
std::size_t TextEditing::stepCharacter(const text::Document& content, std::size_t position, bool forward) {
    const std::size_t line = content.getLineOf(position);
    const std::size_t start = content.getLineStart(line);
    const std::size_t end = content.getLineEnd(line);
    if (forward && position >= end) {
        return std::min(position + 1, content.size());
    }

    if (!forward && position <= start) {
        return position == 0 ? 0 : position - 1;
    }

    const std::u32string codePoints = core::Utf8::decode(content.getText(start, end));
    std::vector<bool> starts;
    text::Segmenter().findGraphemeStarts(codePoints, starts);
    const std::size_t index = core::Utf8::countCodePoints(content.getText(start, position));
    std::size_t reached = index;
    if (forward) {
        do {
            ++reached;
        } while (reached < starts.size() && !starts[reached]);
    } else {
        do {
            --reached;
        } while (reached > 0 && !starts[reached]);
    }

    return content.convert(content.convert(start, text::Document::Unit::Byte, text::Document::Unit::CodePoint) + reached, text::Document::Unit::CodePoint, text::Document::Unit::Byte);
}

// Backward moves reach the start of the word before the position. Forward moves reach the end of the next word on Apple platforms and the start of the word after it elsewhere.
std::size_t TextEditing::stepWord(const text::Document& content, std::size_t position, bool forward, bool toWordEnd) {
    std::size_t at = position;
    if (!forward) {
        while (at > 0 && !isWordCharacter(content.getCodePoint(stepCharacter(content, at, false)))) {
            at = stepCharacter(content, at, false);
        }

        while (at > 0 && isWordCharacter(content.getCodePoint(stepCharacter(content, at, false)))) {
            at = stepCharacter(content, at, false);
        }

        return at;
    }

    at = skipForward(content, at, !toWordEnd);
    return skipForward(content, at, toWordEnd);
}

std::size_t TextEditing::skipForward(const text::Document& content, std::size_t position, bool word) {
    std::size_t at = position;
    while (at < content.size() && isWordCharacter(content.getCodePoint(at)) == word) {
        at = stepCharacter(content, at, true);
    }

    return at;
}

std::size_t TextEditing::toBytes(const text::Document& content, std::size_t codePoint) {
    const std::size_t clamped = std::min(codePoint, content.count(text::Document::Unit::CodePoint));
    return content.convert(clamped, text::Document::Unit::CodePoint, text::Document::Unit::Byte);
}

std::size_t TextEditing::toCodePoints(const text::Document& content, std::size_t offset) {
    return content.convert(offset, text::Document::Unit::Byte, text::Document::Unit::CodePoint);
}

CaretPlace TextEditing::toView(CaretPlace target) const {
    return {.position = toCodePoints(document, target.position), .endsRow = target.endsRow};
}

CaretPlace TextEditing::fromView(CaretPlace target) const {
    return {.position = toBytes(document, target.position), .endsRow = target.endsRow};
}

std::string TextEditing::prepare(std::string_view value, std::optional<std::size_t> room) const {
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

        core::Utf8::append(prepared, codePoint);
        ++kept;
    }

    return prepared;
}

// Without a view every line is one row.
CaretPlace TextEditing::moveToEdge(CaretPlace head, Command command, const ShownText* view) const {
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

CaretPlace TextEditing::moveHead(const text::Selection::Range& range, Command command, const Surroundings& surroundings, float goal) const {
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

std::vector<float> TextEditing::findGoals(const ShownText& view) const {
    if (goals && goals->selection == selection) {
        return goals->across;
    }

    std::vector<float> across;
    for (const text::Selection::Range& range : selection.getRanges()) {
        across.push_back(view.getCaretBox(toView({.position = range.head, .endsRow = range.endsRow})).x);
    }

    return across;
}

// A move without extending collapses a selection to the side it goes to on the first press, as every platform does, and only moves a caret.
TextEditing::Result TextEditing::move(Command command, bool extend, const Surroundings& surroundings) {
    const bool alongLines = command == Command::MoveUp || command == Command::MoveDown || command == Command::MovePageUp || command == Command::MovePageDown;
    const bool aims = alongLines && surroundings.view != nullptr;
    std::vector<float> across = aims ? findGoals(*surroundings.view) : std::vector<float>(selection.size());
    std::vector<text::Selection::Range> moved;
    for (const text::Selection::Range& range : selection.getRanges()) {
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

    Result result = place(text::Selection(std::move(moved), selection.getMainIndex()));
    goals.reset();

    // Carets that met became one, which starts over from where it stands.
    if (aims && across.size() == selection.size()) {
        goals = Goals{.selection = selection, .across = std::move(across)};
    }

    return result;
}

// Each range that is empty grows to the character, word or line start it deletes toward, and ranges that already select text delete what they select. Two carets in one word or line reach for the same text, which goes once.
TextEditing::Result TextEditing::erase(Command command, double time) {
    setComposing(false);
    std::vector<text::ChangeSet::Change> changes;
    for (const text::Selection::Range& range : selection.getRanges()) {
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

    text::ChangeSet set(document.size(), std::move(changes));
    text::Selection after = selection.map(set);
    std::vector<text::Selection::Range> carets;
    for (const text::Selection::Range& range : after.getRanges()) {
        carets.push_back({.anchor = range.getFrom(), .head = range.getFrom()});
    }

    const bool backward = command == Command::DeleteBackward || command == Command::DeleteWordBackward || command == Command::DeleteLineBackward;
    const text::Transaction::Kind kind = backward ? text::Transaction::Kind::Backspacing : text::Transaction::Kind::Deleting;
    return commit(std::move(set), text::Selection(std::move(carets), after.getMainIndex()), kind, time);
}

// A secret field never hands its text to the clipboard, so a cut deletes nothing there either. The ranges join in their order, one line each.
TextEditing::Result TextEditing::copy(bool cut, double time) {
    if (options.secret) {
        return {};
    }

    std::string copied;
    bool first = true;
    for (const text::Selection::Range& range : selection.getRanges()) {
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
        std::vector<text::ChangeSet::Change> changes;
        for (const text::Selection::Range& range : selection.getRanges()) {
            if (!range.empty()) {
                changes.push_back({.from = range.getFrom(), .to = range.getTo()});
            }
        }

        text::ChangeSet set(document.size(), std::move(changes));
        text::Selection after = selection.map(set);
        result = commit(std::move(set), std::move(after), text::Transaction::Kind::Command, time);
    }

    result.copied = std::move(copied);
    return result;
}

// A composition that still runs goes whole with the undo. A step that is not there leaves the text and the composition as they are.
TextEditing::Result TextEditing::travel(bool undo) {
    if (undo ? !history.canUndo() : !history.canRedo()) {
        return {};
    }

    setComposing(false);
    const std::optional<text::Transaction> step = undo ? history.undo(document) : history.redo(document);
    if (!step) {
        return {};
    }

    document = step->changes.apply(document);
    ++textRevision;
    selection = step->selectionAfter;
    return {.textChanged = true, .selectionChanged = true, .changes = step->changes};
}

TextEditing::Result TextEditing::commit(text::ChangeSet changes, text::Selection after, text::Transaction::Kind kind, double time) {
    const text::Document before = document;
    document = changes.apply(document);
    history.add({.changes = changes, .selectionBefore = selection, .selectionAfter = after, .kind = kind, .time = time}, before);

    const bool moved = after != selection;
    selection = std::move(after);
    dragUnit = Unit::Character;
    const bool textChanged = !changes.empty();
    if (textChanged) {
        ++textRevision;
    }

    return {.textChanged = textChanged, .selectionChanged = moved, .changes = std::move(changes)};
}

TextEditing::Result TextEditing::place(text::Selection value) {
    if (value == selection) {
        return {};
    }

    selection = std::move(value);
    history.breakGroup();
    return {.selectionChanged = true};
}

} // namespace haylen::ui
