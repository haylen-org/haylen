#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/History.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/text/Transaction.hpp"
#include "text/CaretPlace.hpp"
#include "text/CharacterSet.hpp"
#include "text/EditingWindow.hpp"

namespace haylen::text {

class ShownText;

// Edits the text of a field as transactions on a document: typing, deleting, moving and selecting by the keyboard, a mouse and a finger, the clipboard, and undo and redo through the history of the document. Every range of the selection takes each command, so the editors with several carets share the same rules. The caret moves on screen through the view of the text as it shows, so the arrows follow the direction of every run, and it moves in reading order without one. Positions are byte offsets of the document, and the view counts code points.
class Editing final {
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

    // How the text of the field edits: on one line, where every line break it receives becomes a space, or on many, whether copying is refused, as a secret field does, the most code points it holds, or no limit at zero, and the characters it takes, or every one without a set.
    struct Options {
        bool multiline = false;
        bool secret = false;
        std::size_t maxLength = 0;
        std::shared_ptr<const CharacterSet> allowed{};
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
        std::optional<ChangeSet> changes{};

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
        Document document;
        Selection selection;
        History history;
    };

    Editing() = default;
    explicit Editing(const Options& settings) : options(settings) {}

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    void setOptions(Options value) noexcept {
        options = std::move(value);
    }

    // Takes the characters outside the allowed ones that the edits since the last call left out, in the order they came in.
    [[nodiscard]] std::string takeRefused() noexcept {
        return std::exchange(refused, {});
    }

    [[nodiscard]] const Document& getDocument() const noexcept {
        return document;
    }

    // The count of the changes of the text, which tells whether it is still the one that a caller saw, whoever changed it.
    [[nodiscard]] std::uint64_t getTextRevision() const noexcept {
        return textRevision;
    }
    [[nodiscard]] const Selection& getSelection() const noexcept {
        return selection;
    }
    [[nodiscard]] const History& getHistory() const noexcept {
        return history;
    }

    // The pause and the memory of the history, which the history of every document that `restore` brings takes too.
    void setHistoryOptions(const History::Options& value);

    // Counts what an editor keeps beside the text for its last step, as `History::noteMemory` does.
    void noteMemory(std::size_t bytes) {
        history.noteMemory(bytes);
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
    void forgetHistory();

    // Tells that an input method composes in the text or that it stopped. The edits of a composition join into one step of undo, so no step leaves half of a word that the person never typed, while a composition that only adds letters or only deletes them counts as typing them, as `History::endComposition` tells. Every edit but those of the platform ends the composition.
    void setComposing(bool value);
    [[nodiscard]] bool isComposing() const noexcept {
        return composing;
    }

    // Types text over every range of the selection, within the length limit of the field.
    Result insert(std::string_view value, double time);

    Result run(Command command, bool extend, const Surroundings& surroundings);

    // Replaces a range with text and puts the selection where it is asked, as a native field or a screen reader edits the text, with the kind of edit that undo groups it by.
    Result replace(std::size_t from, std::size_t to, std::string_view value, const Selection& after, Transaction::Kind kind, double time);

    // Replaces ranges that are sorted and lie apart at once, as one step of undo, such as every match of a search.
    Result replace(std::vector<ChangeSet::Change> changes, const Selection& after, Transaction::Kind kind, double time);

    // Turns the text that reaches the field into what the field holds: line breaks become line feeds, or spaces on one line, the characters that the field does not take leave, and the text keeps no more code points than `room` allows when it is limited.
    [[nodiscard]] std::string prepare(std::string_view value, std::optional<std::size_t> room);

    // Takes the whole text that the native field of the platform or the system reports for the field, with its selection from `selectionStart` to `selectionEnd` in code points, within the length limit of the field. The change between the document and the text is one edit, so undo steps back by what the platform changed alone.
    Result take(std::string_view value, std::size_t selectionStart, std::size_t selectionEnd, double time);

    // Takes the text that the native field reports for the window of the document that it holds, with its selection in code points from the start of the window, within the length limit of the field, which counts the text outside the window too.
    Result take(std::string_view value, std::size_t selectionStart, std::size_t selectionEnd, const EditingWindow& window, double time);

    // Places the selection, as a screen reader or the edit menu of the system does. Ranges outside the document or inside a character are refused with an exception.
    Result select(const Selection& value);

    // A press of a mouse or a tap of a finger at a position: one click puts the caret there or extends the selection to it, two select the word there and three select its line, or the whole text of a field of one line. A drag that follows extends the selection by the same unit.
    Result press(CaretPlace target, int clicks, bool extend);
    Result drag(CaretPlace target);

    // The word around a position, from the start of its first character to the end of its last, or the empty range at the position between two words.
    [[nodiscard]] static std::pair<std::size_t, std::size_t> findWord(const Document& content, std::size_t position);

  private:
    // How far a drag extends the selection, by the clicks of the press that started it.
    enum class Unit : std::uint8_t {
        Character,
        Word,
        Line,
    };

    // Where each caret started across the lines as moves along them follow each other, so a caret that passed a short line comes back to its place on the next long one. It holds only while the selection is still the one that the last of those moves left.
    struct Goals {
        Selection selection;
        std::vector<float> across;
    };

    // Steps over the characters of a document, whose starts it finds once for each line it comes to, so a walk over a long word costs what its line costs once.
    class CharacterWalk {
      public:
        explicit CharacterWalk(const Document& walked) noexcept : content(walked) {}

        // Returns where the character after the position ends, or where the one before it starts.
        [[nodiscard]] std::size_t step(std::size_t position, bool forward);

      private:
        void enterLine(std::size_t position);

        const Document& content;

        // The offsets where the characters of the line start, with the end of the line after them, which is empty before the first step.
        std::vector<std::size_t> bounds;
    };

    [[nodiscard]] static bool isWordCharacter(char32_t codePoint) noexcept;

    // Tells whether the character at a position belongs to a word.
    [[nodiscard]] static bool isInWord(CharacterWalk& walk, const Document& content, std::size_t position);
    [[nodiscard]] static std::size_t stepCharacter(const Document& content, std::size_t position, bool forward);
    [[nodiscard]] static std::size_t stepWord(const Document& content, std::size_t position, bool forward, bool toWordEnd);
    [[nodiscard]] static std::size_t skipForward(CharacterWalk& walk, const Document& content, std::size_t position, bool word);
    [[nodiscard]] static std::size_t toBytes(const Document& content, std::size_t codePoint);
    [[nodiscard]] static std::size_t toCodePoints(const Document& content, std::size_t offset);

    // Whether the field takes a character, a line break as what it becomes in the field.
    [[nodiscard]] bool takes(char32_t codePoint) const noexcept;

    // How many of the first code points of a text the field takes, which is where a place among them lands once the others left.
    [[nodiscard]] std::size_t countTaken(std::string_view value, std::size_t codePoints) const;

    // Places in the code points of the view, which the document counts in bytes.
    [[nodiscard]] CaretPlace toView(CaretPlace target) const;
    [[nodiscard]] CaretPlace fromView(CaretPlace target) const;

    // The place of the head of a range after a move, which along the lines aims for the point `goal` across them.
    [[nodiscard]] CaretPlace moveHead(const Selection::Range& range, Command command, const Surroundings& surroundings, float goal) const;
    [[nodiscard]] CaretPlace moveToEdge(CaretPlace head, Command command, const ShownText* view) const;

    Result write(std::string_view value, Transaction::Kind kind, double time);
    // The point across the lines that each caret aims for in a move along them.
    [[nodiscard]] std::vector<float> findGoals(const ShownText& view) const;

    Result move(Command command, bool extend, const Surroundings& surroundings);
    Result erase(Command command, double time);
    Result copy(bool cut, double time);
    Result travel(bool undo);

    // Applies changes with the selection after them and records them in the history.
    Result commit(ChangeSet changes, Selection after, Transaction::Kind kind, double time);
    Result place(Selection value);

    Options options;
    std::string refused;
    Document document;
    std::uint64_t textRevision = 0;
    Selection selection;
    History history;
    History::Options historyOptions;
    bool composing = false;

    // Where the last edit of the platform ended in the text while the selection is still the one that came with it, since some platforms report the caret of an edit after its text.
    std::optional<std::size_t> typedEnd;
    Unit dragUnit = Unit::Character;
    std::pair<std::size_t, std::size_t> dragOrigin{};
    std::optional<Goals> goals;
};

} // namespace haylen::text
