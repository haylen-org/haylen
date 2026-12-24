#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/platform/SystemInfo.hpp"
#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/History.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/text/Transaction.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "ui/editing/CaretPlace.hpp"
#include "ui/editing/TextWindow.hpp"

namespace haylen::ui {

class ShownText;

// Edits the text of a field as transactions on a document: typing, deleting, moving and selecting by the keyboard, a mouse and a finger, the clipboard, and undo and redo through the history of the document. Every range of the selection takes each command, so the editors with several carets share the same rules. The caret moves on screen through the view of the text as it shows, so the arrows follow the direction of every run, and it moves in reading order without one. Positions are byte offsets of the document, and the view counts code points.
class TextEditing final {
  public:
    // A line is a line of the document, which wraps into rows on screen. The row moves go to the left and the right end of the row that shows the caret, and the home and end moves to its start and its end, and from there to the ends of its line.
    enum class Command : std::uint8_t {
        MoveLeft,
        MoveRight,
        MoveUp,
        MoveDown,
        MoveWordBackward,
        MoveWordForward,
        MoveLineStart,
        MoveLineEnd,
        MoveRowLeft,
        MoveRowRight,
        MoveHome,
        MoveEnd,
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

    // What a command reads besides the document: the text as it shows, which moves the caret on screen, the height of a page in the points of that view, the text on the clipboard that a paste inserts, and the time in seconds, which joins quick edits of one kind into one step of undo.
    struct Surroundings {
        const ShownText* view = nullptr;
        float page = 0.0F;
        std::string_view clipboard{};
        double time = 0.0;
    };

    // What an edit changed, the changes of its text, which apply to the document before it, and for a copy or a cut the text that goes on the clipboard.
    struct Result {
        bool textChanged = false;
        bool selectionChanged = false;
        std::optional<std::string> copied{};
        std::optional<text::ChangeSet> changes{};

        [[nodiscard]] bool isChanged() const noexcept {
            return textChanged || selectionChanged;
        }

        // Adds what a later edit changed, whose changes follow these and whose copied text replaces the one before.
        void merge(Result later) {
            textChanged = textChanged || later.textChanged;
            selectionChanged = selectionChanged || later.selectionChanged;
            if (later.copied) {
                copied = std::move(later.copied);
            }

            if (changes && later.changes) {
                changes = changes->compose(*later.changes);
            } else if (later.changes) {
                changes = std::move(later.changes);
            }
        }
    };

    // The document, the selection and the history of the editing, which an editor keeps for a document it stops showing and brings back when it shows the document again.
    struct State {
        text::Document document;
        text::Selection selection;
        text::History history;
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

    // The count of the changes of the text, which tells whether it is still the one that a caller saw, whoever changed it.
    [[nodiscard]] std::uint64_t getTextRevision() const noexcept {
        return textRevision;
    }
    [[nodiscard]] const text::Selection& getSelection() const noexcept {
        return selection;
    }
    [[nodiscard]] const text::History& getHistory() const noexcept {
        return history;
    }

    // Takes a text that the app gave the field, which starts a new history with the caret at its end. A text the same as the document changes nothing.
    bool reset(std::string_view value);

    // Returns the state of the editing, and takes one back in place of the current one.
    [[nodiscard]] State save() const;
    void restore(State value);

    // Marks the text as the one the app saved, which the history tells from the edits after it.
    void markSaved() noexcept {
        history.markSaved();
    }

    // Drops every step of undo and redo, as a secret field does once its editing ends, so nothing that the person typed there comes back.
    void forgetHistory() noexcept;

    // Tells that an input method composes in the text or that it stopped. The edits of a composition join into one step of undo, so no step leaves half of a word that the person never typed, and every edit but those of the platform ends the composition.
    void setComposing(bool value);
    [[nodiscard]] bool isComposing() const noexcept {
        return composing;
    }

    // Types text over every range of the selection, within the length limit of the field.
    Result insert(std::string_view value, double time);

    Result run(Command command, bool extend, const Surroundings& surroundings);

    // Replaces a range with text and puts the selection where it is asked, as a native field or a screen reader edits the text, with the kind of edit that undo groups it by.
    Result replace(std::size_t from, std::size_t to, std::string_view value, const text::Selection& after, text::Transaction::Kind kind, double time);

    // Replaces ranges that are sorted and lie apart at once, as one step of undo, such as every match of a search.
    Result replace(std::vector<text::ChangeSet::Change> changes, const text::Selection& after, text::Transaction::Kind kind, double time);

    // Turns the text that reaches the field into what the field holds: line breaks become line feeds, or spaces on one line, and the text keeps no more code points than `room` allows when it is limited.
    [[nodiscard]] std::string prepare(std::string_view value, std::optional<std::size_t> room) const;

    // Takes the whole text that the native field of the platform or the system reports for the field, with its selection from `selectionStart` to `selectionEnd` in code points, within the length limit of the field. The change between the document and the text is one edit, so undo steps back by what the platform changed alone.
    Result take(std::string_view value, std::size_t selectionStart, std::size_t selectionEnd, double time);

    // Takes the text that the native field reports for the window of the document that it holds, with its selection in code points from the start of the window, within the length limit of the field, which counts the text outside the window too.
    Result take(std::string_view value, std::size_t selectionStart, std::size_t selectionEnd, const TextWindow& window, double time);

    // Places the selection, as a screen reader or the edit menu of the system does. Ranges outside the document or inside a character are refused with an exception.
    Result select(const text::Selection& value);

    // A press of a mouse or a tap of a finger at a position: one click puts the caret there or extends the selection to it, two select the word there and three select its line, or the whole text of a field of one line. A drag that follows extends the selection by the same unit.
    Result press(CaretPlace target, int clicks, bool extend);
    Result drag(CaretPlace target);

    // The command that a key asks for by the conventions of the keys, or nothing when the key edits nothing, such as a letter, which reaches the field as typed text instead.
    [[nodiscard]] static std::optional<Binding> findBinding(const KeyEvent& event, Keys keys);

    // The conventions of the keys of a system: Apple platforms edit with the Command and Option keys, a page with the keys of the system its browser runs on, and the other systems with the Control key.
    [[nodiscard]] static Keys getKeys(platform::SystemInfo::Os os) noexcept;

    // Returns whether a native field takes the key, as one that edits or leaves the field or a letter of a shortcut such as copy, paste and undo, so the key never reaches the app while the field edits.
    [[nodiscard]] static bool isNativeKey(input::Key key) noexcept;

    // The word around a position, from the start of its first character to the end of its last, or the empty range at the position between two words.
    [[nodiscard]] static std::pair<std::size_t, std::size_t> findWord(const text::Document& content, std::size_t position);

  private:
    // How far a drag extends the selection, by the clicks of the press that started it.
    enum class Unit : std::uint8_t {
        Character,
        Word,
        Line,
    };

    // Where each caret started across the lines as moves along them follow each other, so a caret that passed a short line comes back to its place on the next long one. It holds only while the selection is still the one that the last of those moves left.
    struct Goals {
        text::Selection selection;
        std::vector<float> across;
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

    // The bindings that every convention shares, then those of Apple platforms and those of the others. A binding with Shift comes before the same key without it. The tables live in functions, where the type of their bindings is complete.
    [[nodiscard]] static std::span<const KeyBinding> getSharedBindings() noexcept;
    [[nodiscard]] static std::span<const KeyBinding> getAppleBindings() noexcept;
    [[nodiscard]] static std::span<const KeyBinding> getStandardBindings() noexcept;

    // Finds the binding of a key in a table, with the keys that stand for `primary` and `word` on Apple platforms or elsewhere. The bindings of the Control key of Apple platforms count only where `control` lets them, since a page may run on another system, where Control is the primary key.
    [[nodiscard]] static std::optional<Binding> matchBinding(const KeyEvent& event, bool apple, bool control, std::span<const KeyBinding> table);
    [[nodiscard]] static bool isWordCharacter(char32_t codePoint) noexcept;
    [[nodiscard]] static std::size_t stepCharacter(const text::Document& content, std::size_t position, bool forward);
    [[nodiscard]] static std::size_t stepWord(const text::Document& content, std::size_t position, bool forward, bool toWordEnd);
    [[nodiscard]] static std::size_t skipForward(const text::Document& content, std::size_t position, bool word);
    [[nodiscard]] static std::size_t toBytes(const text::Document& content, std::size_t codePoint);
    [[nodiscard]] static std::size_t toCodePoints(const text::Document& content, std::size_t offset);

    // Places in the code points of the view, which the document counts in bytes.
    [[nodiscard]] CaretPlace toView(CaretPlace target) const;
    [[nodiscard]] CaretPlace fromView(CaretPlace target) const;

    // The place of the head of a range after a move, which along the lines aims for the point `goal` across them.
    [[nodiscard]] CaretPlace moveHead(const text::Selection::Range& range, Command command, const Surroundings& surroundings, float goal) const;
    [[nodiscard]] CaretPlace moveToEdge(CaretPlace head, Command command, const ShownText* view) const;

    Result write(std::string_view value, text::Transaction::Kind kind, double time);
    // The point across the lines that each caret aims for in a move along them.
    [[nodiscard]] std::vector<float> findGoals(const ShownText& view) const;

    Result move(Command command, bool extend, const Surroundings& surroundings);
    Result erase(Command command, double time);
    Result copy(bool cut, double time);
    Result travel(bool undo);

    // Applies changes with the selection after them and records them in the history.
    Result commit(text::ChangeSet changes, text::Selection after, text::Transaction::Kind kind, double time);
    Result place(text::Selection value);

    Options options;
    text::Document document;
    std::uint64_t textRevision = 0;
    text::Selection selection;
    text::History history;
    bool composing = false;
    Unit dragUnit = Unit::Character;
    std::pair<std::size_t, std::size_t> dragOrigin{};
    std::optional<Goals> goals;
};

} // namespace haylen::ui
