#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/History.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/text/Transaction.hpp"
#include "haylen/ui/input/KeyEvent.hpp"

namespace haylen::ui {

class TextView;

// Edits the text of a field as transactions on a document: typing, deleting, moving and selecting by the keyboard, a mouse and a finger, the clipboard, and undo and redo through the history of the document. Every range of the selection takes each command, so the editors with several carets share the same rules. The caret moves on screen through the view of the text as it shows, so the arrows follow the direction of every run, and it moves in reading order without one. Positions are byte offsets of the document, and the view counts code points.
class TextEditing final {
  public:
    enum class Command : std::uint8_t {
        MoveLeft,
        MoveRight,
        MoveUp,
        MoveDown,
        MoveWordBackward,
        MoveWordForward,
        MoveLineStart,
        MoveLineEnd,
        MovePageUp,
        MovePageDown,
        MoveDocumentStart,
        MoveDocumentEnd,
        DeleteBackward,
        DeleteForward,
        DeleteWordBackward,
        DeleteWordForward,
        DeleteLineBackward,
        SelectAll,
        Cut,
        Copy,
        Paste,
        Undo,
        Redo,
    };

    // The keys that edit text by the conventions of a family of systems: the Command and Option keys of Apple platforms, the Control key of the others, and both on a page, whose browser may run on either.
    enum class Keys : std::uint8_t {
        Apple,
        Standard,
        Browser,
    };

    // A command that a key asks for, and whether it extends the selection instead of moving the caret.
    struct Binding {
        Command command = Command::MoveLeft;
        bool extend = false;

        [[nodiscard]] bool operator==(const Binding&) const noexcept = default;
    };

    // How the text of the field edits: on one line, where every line break it receives becomes a space, or on many, whether copying is refused, as a secret field does, and the most code points it holds, or no limit at zero.
    struct Options {
        bool multiline = false;
        bool secret = false;
        std::size_t maxLength = 0;
    };

    // What a command reads besides the document: the view of the text as it shows, which moves the caret on screen, the height of a page in the points of that view, the text on the clipboard that a paste inserts, and the time in seconds, which joins quick edits of one kind into one step of undo.
    struct Surroundings {
        const TextView* view = nullptr;
        float page = 0.0F;
        std::string_view clipboard{};
        double time = 0.0;
    };

    // What an edit changed, and for a copy or a cut the text that goes on the clipboard.
    struct Result {
        bool textChanged = false;
        bool selectionChanged = false;
        std::optional<std::string> copied{};

        [[nodiscard]] bool isChanged() const noexcept {
            return textChanged || selectionChanged;
        }
    };

    TextEditing() = default;
    explicit TextEditing(const Options& settings) : options(settings) {}

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    void setOptions(const Options& value) noexcept {
        options = value;
    }

    [[nodiscard]] const text::Document& getDocument() const noexcept {
        return document;
    }
    [[nodiscard]] const text::Selection& getSelection() const noexcept {
        return selection;
    }
    [[nodiscard]] const text::History& getHistory() const noexcept {
        return history;
    }

    // Takes a text that the app gave the field, which starts a new history with the caret at its end. A text the same as the document changes nothing.
    bool reset(std::string_view value);

    // Types text over every range of the selection, within the length limit of the field.
    Result insert(std::string_view value, double time);

    Result run(Command command, bool extend, const Surroundings& surroundings);

    // Replaces a range with text and puts the selection where it is asked, as a native field or a screen reader edits the text, with the kind of edit that undo groups it by.
    Result replace(std::size_t from, std::size_t to, std::string_view value, const text::Selection& after, text::Transaction::Kind kind, double time);

    // Places the selection, as a screen reader or the edit menu of the system does. Ranges outside the document or inside a character are refused with an exception.
    Result select(const text::Selection& value);

    // A press of a mouse or a tap of a finger at a position: one click puts the caret there or extends the selection to it, two select the word there and three select its line, or the whole text of a field of one line. A drag that follows extends the selection by the same unit.
    Result press(std::size_t position, int clicks, bool extend);
    Result drag(std::size_t position);

    // The command that a key asks for by the conventions of the keys, or nothing when the key edits nothing, such as a letter, which reaches the field as typed text instead.
    [[nodiscard]] static std::optional<Binding> findBinding(const KeyEvent& event, Keys keys);

    // The word around a position, from the start of its first character to the end of its last, or the empty range at the position between two words.
    [[nodiscard]] static std::pair<std::size_t, std::size_t> findWord(const text::Document& content, std::size_t position);

  private:
    // How far a drag extends the selection, by the clicks of the press that started it.
    enum class Unit : std::uint8_t {
        Character,
        Word,
        Line,
    };

    // A key and the modifiers it is bound with: `primary`, which is Command on Apple platforms and Control elsewhere, `word`, which is Option on Apple platforms and Control elsewhere, the Control key itself, and Shift when it is part of the binding. Shift on a key that moves the caret extends the selection instead.
    struct KeyBinding {
        input::Key key = input::Key::Unknown;
        bool primary = false;
        bool word = false;
        bool control = false;
        bool shift = false;
        Command command = Command::MoveLeft;
    };

    // The bindings that every convention shares, then those of Apple platforms and those of the others. A binding with Shift comes before the same key without it.
    static constexpr auto kSharedBindings = std::to_array<KeyBinding>({
        {.key = input::Key::Left, .command = Command::MoveLeft}, {.key = input::Key::Right, .command = Command::MoveRight}, {.key = input::Key::Up, .command = Command::MoveUp}, {.key = input::Key::Down, .command = Command::MoveDown}, {.key = input::Key::Left, .word = true, .command = Command::MoveWordBackward}, {.key = input::Key::Right, .word = true, .command = Command::MoveWordForward}, {.key = input::Key::Home, .command = Command::MoveLineStart}, {.key = input::Key::End, .command = Command::MoveLineEnd}, {.key = input::Key::PageUp, .command = Command::MovePageUp}, {.key = input::Key::PageDown, .command = Command::MovePageDown}, {.key = input::Key::Backspace, .command = Command::DeleteBackward}, {.key = input::Key::Delete, .command = Command::DeleteForward}, {.key = input::Key::Backspace, .word = true, .command = Command::DeleteWordBackward}, {.key = input::Key::Delete, .word = true, .command = Command::DeleteWordForward}, {.key = input::Key::A, .primary = true, .command = Command::SelectAll}, {.key = input::Key::C, .primary = true, .command = Command::Copy}, {.key = input::Key::X, .primary = true, .command = Command::Cut}, {.key = input::Key::V, .primary = true, .command = Command::Paste}, {.key = input::Key::Z, .primary = true, .shift = true, .command = Command::Redo}, {.key = input::Key::Z, .primary = true, .command = Command::Undo},
    });
    static constexpr auto kAppleBindings = std::to_array<KeyBinding>({
        {.key = input::Key::Left, .primary = true, .command = Command::MoveLineStart},
        {.key = input::Key::Right, .primary = true, .command = Command::MoveLineEnd},
        {.key = input::Key::Up, .primary = true, .command = Command::MoveDocumentStart},
        {.key = input::Key::Down, .primary = true, .command = Command::MoveDocumentEnd},
        {.key = input::Key::Up, .word = true, .command = Command::MoveLineStart},
        {.key = input::Key::Down, .word = true, .command = Command::MoveLineEnd},
        {.key = input::Key::Backspace, .primary = true, .command = Command::DeleteLineBackward},
        {.key = input::Key::A, .control = true, .command = Command::MoveLineStart},
        {.key = input::Key::E, .control = true, .command = Command::MoveLineEnd},
    });
    static constexpr auto kStandardBindings = std::to_array<KeyBinding>({
        {.key = input::Key::Home, .primary = true, .command = Command::MoveDocumentStart},
        {.key = input::Key::End, .primary = true, .command = Command::MoveDocumentEnd},
        {.key = input::Key::Y, .primary = true, .command = Command::Redo},
        {.key = input::Key::Delete, .shift = true, .command = Command::Cut},
        {.key = input::Key::Insert, .primary = true, .command = Command::Copy},
        {.key = input::Key::Insert, .shift = true, .command = Command::Paste},
    });

    // Finds the binding of a key in a table, with the keys that stand for `primary` and `word` on Apple platforms or elsewhere. The bindings of the Control key of Apple platforms count only where `control` lets them, since a page may run on another system, where Control is the primary key.
    [[nodiscard]] static std::optional<Binding> matchBinding(const KeyEvent& event, bool apple, bool control, std::span<const KeyBinding> table);
    [[nodiscard]] static bool isWordCharacter(char32_t codePoint) noexcept;
    [[nodiscard]] static std::size_t stepCharacter(const text::Document& content, std::size_t position, bool forward);
    [[nodiscard]] static std::size_t stepWord(const text::Document& content, std::size_t position, bool forward, bool toWordEnd);
    [[nodiscard]] static std::size_t skipForward(const text::Document& content, std::size_t position, bool word);
    [[nodiscard]] static std::size_t toBytes(const text::Document& content, std::size_t codePoint);
    [[nodiscard]] static std::size_t toCodePoints(const text::Document& content, std::size_t offset);

    // Turns the text that reaches the field into what the field holds: line breaks become line feeds, or spaces on one line, and the text keeps no more code points than `room` allows when it is limited.
    [[nodiscard]] std::string prepare(std::string_view value, std::optional<std::size_t> room) const;

    // The head of a range after a move.
    [[nodiscard]] std::size_t moveHead(const text::Selection::Range& range, Command command, const Surroundings& surroundings) const;

    Result write(std::string_view value, text::Transaction::Kind kind, double time);
    Result move(Command command, bool extend, const Surroundings& surroundings);
    Result erase(Command command, double time);
    Result copy(bool cut, double time);
    Result travel(bool undo);

    // Applies changes with the selection after them and records them in the history.
    Result commit(text::ChangeSet changes, text::Selection after, text::Transaction::Kind kind, double time);
    Result place(text::Selection value);

    Options options;
    text::Document document;
    text::Selection selection;
    text::History history;
    Unit dragUnit = Unit::Character;
    std::pair<std::size_t, std::size_t> dragOrigin{};
};

} // namespace haylen::ui
