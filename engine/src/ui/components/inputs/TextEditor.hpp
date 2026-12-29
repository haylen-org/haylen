#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Search.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "input/EditingKeys.hpp"
#include "text/CaretPlace.hpp"
#include "text/Editing.hpp"
#include "ui/editing/EditableText.hpp"
#include "ui/editing/LoupeSource.hpp"
#include "ui/editing/SelectionNotice.hpp"
#include "ui/editing/TextEditorView.hpp"

namespace haylen::ui {

class TextSession;

// An editor of long documents: only the lines that show are laid out, the person edits with several carets at once, the lines wrap at the width of the editor or run past it, an optional gutter numbers them, and the editor keeps the text, the carets, the history and the scroll of every document it showed, so a document that shows again comes back as it was. The document is the source of its text, which the `change` event reports without the text, and the property `value` reads it whole. The code editor is a kind over it, which colors the lines, marks the gutter and types code through the hooks that it overrides, and the rich text editor is another, which styles the text of its lines.
class TextEditor : public Component, public LoupeSource, protected TextEditorView::Shaper {
  public:
    // The person changed the text, and whether the text is the one that the command `markSaved` last marked.
    struct Changed {
        static constexpr std::string_view kName = "change";

        bool saved = false;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("TextEditorChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::saved>("saved");
        }
    };

    // The search of the editor found its matches again: how many, at most `kMatchLimit`, and the sentence that tells why a query found none, such as one that is no valid regular expression, or nothing.
    struct Searched {
        static constexpr std::string_view kName = "search";

        int count = 0;
        std::string error;

        static void describe(core::TypeBuilder<Searched>& type) {
            type.name("TextEditorSearched").category(core::TypeDescriptor::Category::Event).field<&Searched::count>("count").field<&Searched::error>("error");
        }
    };

    // The most matches that the search of an editor finds and shows.
    static constexpr std::size_t kMatchLimit = 100000;

    // How often in a frame the scroll follows lines that take their measured heights as they come to show, which settles in two or three.
    static constexpr int kSettlePasses = 4;

    // A document up to this many bytes searches as it draws, and a longer one on the task pool, so the frame never waits for its search.
    static constexpr std::size_t kInlineSearch = 65536;

    static void describe(KindBuilder<TextEditor>& builder);

    // Reads the search, the document and the text that a GUI gives the editor, and reads them back.
    void readSearch(PropertyReader& reader, std::string_view name, Invalidation what);

    // Reads how typing joins into steps of undo and the memory that the steps of each document keep, and reads them back.
    void readUndo(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeUndo(std::string_view name) const;
    [[nodiscard]] core::Json writeSearch(std::string_view name) const;
    void readDocument(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeDocument(std::string_view name) const;
    void readValue(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeValue(std::string_view name) const;

    TextEditor() = default;

    // The commands `undo`, `redo`, `selectAll`, `markSaved`, `addCaretAbove`, `addCaretBelow`, `goToLine`, which takes the number of a line from one, `findNext`, `findPrevious` and `selectMatches`, which follow the search, and `replace` and `replaceAll`, which take the text that replaces a match.
    void command(Context& context, std::string_view name, const core::Json& arguments) override;

    // The loupe of touch editing magnifies the editor as it shows, with its selection and its carets.
    [[nodiscard]] math::Vec2 getLoupeOffset() const noexcept override {
        return look.offset;
    }
    void paintLoupe(Painter& painter, Context& context) const override;

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;

    [[nodiscard]] bool answersAccept() const noexcept override {
        return true;
    }

  protected:
    // An editor that takes the place of one that edited goes on with its selection.
    void saveKeptState(NodeStateStore::State& state) const override;
    void restoreKeptState(const NodeStateStore::State& state) override;

    // What a kind over the editor starts with: its common properties, whether the lines wrap, whether the gutter numbers them and the font of the lines.
    struct Defaults {
        CommonProperties common{};
        bool wrap = true;
        bool lineNumbers = false;
        Theme::Font font = Theme::Font::Body;
    };

    explicit TextEditor(const Defaults& defaults) : Component(defaults.common), wrap(defaults.wrap), lineNumbers(defaults.lineNumbers), font(defaults.font) {}

    // Describes the properties of the editor for the kind and every kind over it.
    template <typename Kind> static void describeEditor(KindBuilder<Kind>& builder) {
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
        builder.template event<Changed>().template event<Searched>();
        builder.template custom<&TextEditor::readDocument, &TextEditor::writeDocument>("document", {.invalidation = measured});
        builder.template custom<&TextEditor::readValue, &TextEditor::writeValue>("value", {.invalidation = measured});
        builder.template custom<&TextEditor::readSearch, &TextEditor::writeSearch>("search", {.invalidation = Invalidation::kPaint});
        builder.template custom<&TextEditor::readUndo, &TextEditor::writeUndo>("undo", {});
        builder.template property<&TextEditor::wrap>("wrap", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template property<&TextEditor::lineNumbers>("lineNumbers", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template property<&TextEditor::readOnly>("readOnly", {.invalidation = Invalidation::kAccessibility, .flags = inspected});
        builder.template choice<&TextEditor::font>("font", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template property<&TextEditor::rows>("rows", {.invalidation = Invalidation::kLayout, .minimum = 1, .maximum = 1000, .flags = inspected});
        builder.template property<&TextEditor::scrolling, &EditableText::Scrolling::barWanted>("scrollbar", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template choice<&TextEditor::scrolling, &EditableText::Scrolling::physics>("scrollPhysics", {.flags = inspected});
        builder.template property<&TextEditor::penScrolls>("penScrolls", {.flags = inspected});
    }

    // Types the text of keys over every range, which a kind over the editor turns into the edits of its own, such as the pairs of brackets of code.
    [[nodiscard]] virtual text::Editing::Result type(Context& context, std::string_view typed);

    // Runs a command of a key, which a kind over the editor may run its own way, such as a backspace between an empty pair of brackets.
    [[nodiscard]] virtual text::Editing::Result runCommand(text::Editing::Command command, bool extend, const text::Editing::Surroundings& around);

    // Follows an edit that the native field of the platform made, with the edits of its own that a kind over the editor adds after it, such as the indentation of a new line.
    [[nodiscard]] virtual text::Editing::Result followNative(Context&, const text::Editing::Result&) {
        return {};
    }

    // Counts the bytes that a kind over the editor keeps beside the text for the last step of undo to the memory of the history.
    void noteMemory(std::size_t bytes) {
        editing.noteMemory(bytes);
    }

    // Hears the changes of every edit, a document that replaced the one shown without changes, and every edit or move of the carets once the editor took it.
    virtual void noteEdit(const text::ChangeSet&) {}
    virtual void noteReplaced() {}
    virtual void noteSelection() {}

    // Prepares what the lines show before the editor keeps them, once the lines of this frame are laid out.
    virtual void prepareLines(Context&) {}

    // Appends the colors of the characters of a line that shows, counted in its code points.
    virtual void colorLine(Context&, const TextEditorView::Line&, std::vector<text::ColorRun>&) {}

    // Lays out a line of the document, as plain text in the font of the editor unless a kind over the editor styles its lines.
    [[nodiscard]] bool keepsLines() const noexcept override {
        return true;
    }
    [[nodiscard]] std::shared_ptr<const text::Layout> shapeLine(Context& context, std::size_t line, std::string_view text, const text::Style& lineStyle) override;

    // Keeps how the lines that show draw when a kind over the editor draws them its own way, such as with the styles of rich text, and tells whether it changed, and paints a line that shows, counted among them, at the top-left of its text, or tells that the editor paints the plain text of the line.
    [[nodiscard]] virtual bool keepLineLooks(Context&) {
        return false;
    }
    [[nodiscard]] virtual bool paintLine(Painter&, Context&, std::size_t, math::Vec2) const {
        return false;
    }

    // The width of the lane of the gutter before the numbers, which holds the marks of the lines, how the editor keeps the marks of the lines that show inside it and whether they changed, and how it paints them.
    [[nodiscard]] virtual float getMarkWidth(Context&) const {
        return 0.0F;
    }
    [[nodiscard]] virtual bool keepMarks(Context&, const math::Rect2D&, math::Vec2) {
        return false;
    }
    virtual void paintMarks(Painter&, Context&) const {}

    // Hears a press on the gutter beside a line, counted from zero, at a point in the coordinates the node paints in, and tells whether it took the press, which then neither moves the carets nor starts a selection.
    [[nodiscard]] virtual bool pressGutter(Context&, std::size_t, math::Vec2) {
        return false;
    }

    // Keeps and paints what lies under the text with the selection, such as the boxes of the brackets that match, and tells whether it changed.
    [[nodiscard]] virtual bool keepUnderlay(Context&, math::Vec2) {
        return false;
    }
    virtual void paintUnderlay(Painter&, Context&) const {}

    // Keeps and paints what lies over the lines, such as the underlines of diagnostics, and tells whether it changed.
    [[nodiscard]] virtual bool keepOverlay(Context&, math::Vec2) {
        return false;
    }
    virtual void paintOverlay(Painter&, Context&) const {}

    // A lane before the lines, such as the other document of a comparison, or after them, such as a minimap.
    enum class Lane : std::uint8_t {
        Start,
        End,
    };

    // The width of a lane out of the room that the lines leave it, how the editor keeps what it shows from where the top-left of the document lies, the scroll along the lines and the height of their area, and whether it changed, how it paints both lanes, and the line of the document that a point of the lane at the end, in the coordinates the node paints in, scrolls to the middle of the area. A press on a lane neither moves the carets nor starts a selection.
    [[nodiscard]] virtual float getLaneWidth(Context&, Lane, float) const {
        return 0.0F;
    }
    [[nodiscard]] virtual bool keepLane(Context&, Lane, const math::Rect2D&, math::Vec2, double, float) {
        return false;
    }
    virtual void paintLanes(Painter&, Context&) const {}
    [[nodiscard]] virtual std::optional<std::size_t> findLaneLine(math::Vec2) const {
        return std::nullopt;
    }

    // A list of choices at the caret that a kind over the editor shows, such as the suggestions of a language, which the arrow keys move in, the return and tab keys accept from and the escape key closes while it shows, and which closes when the editing ends.
    enum class Choice : std::uint8_t {
        Previous,
        Next,
        Accept,
        Close,
    };

    [[nodiscard]] virtual bool isChoosing() const {
        return false;
    }
    [[nodiscard]] virtual text::Editing::Result choose(Context&, Choice) {
        return {};
    }

    // Draws what floats over the editor once it drew, such as the list of choices, and tells whether a point in UI coordinates lies on it, so a press there neither ends the editing nor moves the carets.
    virtual void renderPopups(Context&) {}
    [[nodiscard]] virtual bool holdsPoint(math::Vec2) const {
        return false;
    }

    // Hides ranges of lines of the document as it is now, as folds do, from the next frame.
    void hideLines(std::span<const TextEditorView::Hidden> ranges) {
        view.setHidden(ranges);
    }

    // Leaves gaps above lines of the document as it is now, as a comparison does, from the next frame.
    void leaveGaps(std::span<const TextEditorView::Gap> gaps) {
        view.setGaps(gaps);
    }

    [[nodiscard]] text::Editing& getEditing() noexcept {
        return editing;
    }
    [[nodiscard]] const text::Editing& getEditing() const noexcept {
        return editing;
    }
    [[nodiscard]] const TextEditorView& getView() const noexcept {
        return view;
    }
    // The box that clips the lines, in the coordinates the node paints in.
    [[nodiscard]] const math::Rect2D& getTextBox() const noexcept {
        return look.text;
    }
    [[nodiscard]] const std::string& getDocumentName() const noexcept {
        return documentName;
    }
    [[nodiscard]] Theme::Font getFont() const noexcept {
        return font;
    }
    [[nodiscard]] bool isReadOnly() const noexcept {
        return readOnly;
    }
    [[nodiscard]] double getNow() const noexcept {
        return now;
    }
    [[nodiscard]] bool isEditingNow() const noexcept {
        return editingNow;
    }

    // The box of the caret at a position of the document, in UI coordinates, and the position under the pointer while it rests over the text of a line, which a finger never does.
    [[nodiscard]] math::Rect2D getCaretBox(text::CaretPlace target) const;
    [[nodiscard]] std::optional<std::size_t> findRestingOffset(Context& context) const;

    // Takes what an edit or a move of the carets changed: the clipboard, the view, the search and the events of the frame.
    void note(Context& context, text::Editing::Result result);

    // Puts the caret at a position of the document and scrolls it into the area.
    void goTo(Context& context, std::size_t offset);

    // Replaces the text of the document with a new history and the caret at its start, and tells whether the text differed.
    bool resetText(std::string_view value);

    // Appends the boxes of the range of the document on the lines that show, in the coordinates the node paints in, and keeps them in the look when they changed.
    void appendBoxes(std::size_t from, std::size_t to, math::Vec2 offset, std::vector<math::Rect2D>& boxes) const;
    [[nodiscard]] static bool keepBoxes(const std::vector<math::Rect2D>& boxes, std::vector<math::Rect2D>& kept);

    // The positions of the document as the view counts them, in code points, and back, and where the top-left of the document lies in UI coordinates.
    [[nodiscard]] std::size_t toView(std::size_t offset) const;
    [[nodiscard]] text::CaretPlace toView(const text::Selection::Range& range) const;
    [[nodiscard]] std::size_t toDocument(std::size_t position) const;
    [[nodiscard]] math::Vec2 getOrigin() const noexcept;

    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // An input that the editor heard since it last drew, which it applies in order as it draws: a command of the keys, a character that a key typed, a caret that a key adds above or below the carets, the escape key, which leaves one caret or ends the editing, and a key that chooses in the list at the caret.
    struct Step {
        enum class Kind : std::uint8_t {
            Command,
            Character,
            AddCaret,
            Collapse,
            Choose,
        };

        Kind kind = Kind::Command;
        text::Editing::Command command = text::Editing::Command::MoveLeft;
        bool extend = false;
        bool down = false;
        char32_t character = 0;
        Choice choice = Choice::Close;
    };

    // What the search of the editor looks for, which the property `search` sets.
    struct Query {
        std::string text;
        text::Search::Options options;
    };

    // The matches of a query, or what the search throws for a text that it cannot search for.
    using Found = core::Result<std::vector<text::Search::Match>, std::invalid_argument>;

    // Where the editor shows its document from: the line at the top of the area with how far the area starts past the top of that line, which holds while the lines above it take their measured heights, and how far the lines scrolled across.
    struct Place {
        std::size_t line = 0;
        double delta = 0.0;
        double left = 0.0;
    };

    // The state of a document that the editor stopped showing, with the place it showed from.
    struct Kept {
        text::Editing::State state;
        Place place;
    };

    // A line of text with the colors of its characters, or a number of the gutter, as the editor paints it, in the coordinates its node paints in.
    struct ShownLine {
        std::string text;
        math::Vec2 at;
        std::vector<text::ColorRun> colors;
    };

    struct ShownNumber {
        std::string text;
        math::Rect2D box;
    };

    // What the editor shows: its surface, the fades of its lines while they continue past the area, along and across, the gutter with the numbers of the lines, the box that clips the lines beside it, the lines, the boxes of the selections, the carets that show, the underlines of what an input method composes and where the coordinates it paints in lie in UI coordinates.
    struct Look {
        Theme::Surface surface = Theme::Surface::Field;
        bool focused = false;
        math::Rect2D bounds;
        math::Rect2D inner;
        math::Rect2D gutter;
        math::Rect2D text;
        std::optional<graphics2d::Renderer2D::Fade> fade;
        std::optional<graphics2d::Renderer2D::Fade> sideFade;
        Theme::Font font = Theme::Font::Body;
        text::Style style;
        std::vector<ShownLine> lines;
        std::size_t lineCount = 0;
        std::vector<ShownNumber> numbers;
        std::size_t numberCount = 0;
        std::vector<math::Rect2D> matches;
        std::vector<math::Rect2D> selection;
        std::vector<math::Rect2D> carets;
        std::vector<math::Rect2D> composition;
        float compositionWidth = 0.0F;
        bool barShown = false;
        Scrollbar::Look bar;
        math::Vec2 offset;
    };

    // Where the parts of the editor lie inside its bounds: the frame of its surface and the area of its scroll bar, the inner box that leaves the lane of the bar, the gutter, the box of the lines beside it, the area its lines lay out in and the lanes of a kind over the editor before and after the lines.
    struct Geometry {
        math::Insets frame;
        math::Rect2D barArea;
        math::Rect2D inner;
        math::Rect2D gutter;
        math::Rect2D text;
        math::Rect2D area;
        math::Rect2D startLane;
        math::Rect2D endLane;
    };

    [[nodiscard]] Geometry place(Context& context, const math::Rect2D& bounds, Theme::Surface surface, bool barShown) const;
    [[nodiscard]] float getGutterWidth(Context& context) const;

    // The choice that a key makes in the list at the caret while it shows, and the one that an action of the native field makes.
    [[nodiscard]] static std::optional<Choice> findChoice(const KeyEvent& event) noexcept;
    [[nodiscard]] static std::optional<Choice> findChoice(platform::TextInput::Action action) noexcept;

    // Does what a key of the native field asks for.
    void act(Context& context, platform::TextInput::Action action);

    // Leaves one caret, or ends the editing with one.
    void collapse(Context& context);

    void begin(Context& context, ItemStack::Id target, const math::Rect2D& bounds, bool pressed);
    void end(Context& context);

    // Brings the view up to the document after the edits that it did not see, at the scroll of the editor.
    void refresh(Context& context);

    // Scrolls the line that a point of the lane at the end of the lines names to the middle of the area.
    void scrollToLane(Context& context, math::Vec2 point);

    // How far the lines scroll along and across, above an on-screen keyboard that covers the end of the area, and the room that a caret keeps from the sides of the area.
    [[nodiscard]] double getReach(Context& context) const;
    [[nodiscard]] double getReachAcross(Context& context) const;
    [[nodiscard]] static double getCaretMargin(Context& context);

    // Jumps to an offset along or across the lines, within the reach of the document as it is now.
    void moveTo(Context& context, double top);
    void moveAcrossTo(Context& context, double left);

    [[nodiscard]] Place getPlace() const;

    // Scrolls until the document shows from a place, once the lines around it took their heights.
    void hold(Context& context, const Place& place);

    // Shows a document that replaced the one shown without changes, as another document or a value from the GUI does.
    void replaceShown();

    void press(Context& context, const math::Rect2D& bounds, const std::optional<EditableText::EditingPress>& pressed, std::optional<math::Vec2> menuPoint);
    void applySteps(Context& context);

    // Notes what the native field typed, with what the kind over the editor adds to it.
    void takeNative(Context& context, const text::Editing::Result& taken);
    // Runs the moves by rows, the undo and the redo that the person asked of the native field.
    void runNativeCommands(Context& context, TextSession& session, ItemStack::Id editorId);

    // Tells a screen reader the lines that show with the selection, and that they scroll.
    void describeText(Context& context, ItemStack::Id editorId);

    // Returns the selection that a screen reader asked of the editor among the characters that it read, once, and puts a text in the place of those characters.
    [[nodiscard]] std::optional<text::Selection> takeReaderSelection(TextSession& session, ItemStack::Id editorId) const;
    void replaceForReader(Context& context, std::pair<std::uint32_t, std::uint32_t> characters, std::string_view text);

    // Adds a caret on the line above the first caret or below the last one.
    [[nodiscard]] text::Editing::Result addCaret(bool down);

    // Scrolls the lines toward a point of the pointer that drags the selection past an edge, faster the farther it lies, and returns the point on the edge.
    [[nodiscard]] math::Vec2 scrollPast(Context& context, math::Vec2 point);

    // Moves the scroll so the main caret shows inside the area, across and along.
    void followCaret(Context& context);
    void revealCaret(Context& context);

    // Keeps what the editor shows in the look, and returns which of its parts changed.
    [[nodiscard]] bool keepLines(Context& context, const Geometry& geometry, math::Vec2 offset);
    [[nodiscard]] bool keepSelection(Context& context, math::Vec2 offset);
    [[nodiscard]] bool keepMatches(Context& context, math::Vec2 offset);

    // Starts the search again, as it draws for a short document and on the task pool for a long one, and takes its matches once they arrived.
    void startSearch(Context& context);
    void mapMatches(const text::ChangeSet& changes);
    void forgetMatches();
    void takeMatches(Found found);

    // Finds every match of the query, or tells why its text finds none, such as one that is no valid regular expression, while any other failure is thrown.
    [[nodiscard]] static Found findMatches(const text::Document& document, const Query& searched);

    // Finds every match at once for a command that needs them, when the last search no longer holds them.
    void settleMatches();

    // Runs the commands that follow the search.
    [[nodiscard]] text::Editing::Result findMatch(bool backward);
    [[nodiscard]] text::Editing::Result selectMatches();
    [[nodiscard]] text::Editing::Result replaceMatch(std::string_view replacement);
    [[nodiscard]] text::Editing::Result replaceMatches(std::string_view replacement);

    // Returns the query of the search, and throws for a command that needs one while the editor has none.
    const Query& requireQuery(std::string_view command) const;

    // Tells whether a query can find anything, which a regular expression that does not read as one never does.
    [[nodiscard]] static bool isSearchable(const Query& searched);

    [[nodiscard]] bool keepCarets(Context& context, math::Vec2 offset);
    [[nodiscard]] bool keepComposition(Context& context, const TextSession& session, math::Vec2 offset);

    // The position under a point in UI coordinates.
    [[nodiscard]] text::CaretPlace hitTest(math::Vec2 point) const;

    // Places the handles of touch editing at the ends of the main range, or at the main caret, inside the box of the lines.
    void placeHandles(TextSession& session, const Geometry& geometry) const;

    // Paints the editor with the layers of its node, or alone with its selection and its carets in the same list.
    void paintEditor(Painter& painter, Context& context, bool alone) const;
    void paintSelection(Painter& painter, Context& context) const;
    void paintCarets(Painter& painter, Context& context) const;
    void recordSelection(Context& context);
    void recordCaret(Context& context);

    [[nodiscard]] static bool isEditingCommand(text::Editing::Command command) noexcept;

    std::string documentName;
    std::map<std::string, Kept, std::less<>> documents;
    bool wrap = true;
    bool lineNumbers = false;
    bool readOnly = false;
    Theme::Font font = Theme::Font::Body;
    int rows = 10;
    bool penScrolls = true;
    EditableText::Scrolling scrolling;
    SelectionNotice selectionNotice;
    ClampedScroll across;

    // The place that a document which replaced the one shown shows from in the next frame.
    std::optional<Place> restored;

    // The search, its matches in the document as it is now, whether the text or the query changed since the search ran, whether a search runs on the task pool, the count of the searches that started, whose last one alone hands its matches over, and the count and the sentence of a search that arrived, which the next frame reports.
    std::optional<Query> query;
    std::vector<text::Search::Match> matches;
    bool searchStale = false;
    bool searchPending = false;
    std::uint64_t searchCount = 0;
    std::optional<Searched> arrived;

    // Where a press with Shift and Alt started a rectangular selection, as the line and the column that its drag selects from.
    std::optional<std::pair<std::size_t, std::size_t>> rectangleAnchor;

    text::Editing editing{text::Editing::Options{.multiline = true}};
    TextEditorView view;
    std::optional<text::ChangeSet> unseen;
    bool viewStale = false;

    // Whether the mouse drags the selection in this frame, whose way past an edge scrolls the lines instead of the caret.
    bool dragging = false;
    Look look;
    std::vector<text::ColorRun> lineColors;
    std::vector<Step> steps;

    // What the editor ran with in the frame it last drew, which the keys it hears before the next frame read.
    ItemStack::Id item = 0;
    input::EditingKeys::Convention keys = input::EditingKeys::Convention::Standard;
    bool editingNow = false;
    std::optional<text::Selection> keptSelection;
    bool nativeInput = false;
    double now = 0.0;
    double blinkStart = 0.0;
    double wordPress = -1.0;
    // Whether the text or the selection changed, and whether the text changed, since the editor last drew, through the input or the commands of the app between frames.
    bool changedThisFrame = false;
    bool textChanged = false;
    bool following = false;
    bool overflowed = false;

    // Where the lines, the gutter and the lanes around them lie in this frame in UI coordinates, whether a kind over the editor took the last press on the gutter, which then drags nothing, the lane that the last press fell on, where a drag on the lane at the end scrolls, and how far the lines scroll across and along.
    math::Rect2D area;
    math::Rect2D gutterArea;
    bool gutterHeld = false;
    math::Rect2D startArea;
    math::Rect2D endArea;
    std::optional<Lane> laneHeld;
    text::Style style;
    double scrollX = 0.0;
    double scrollY = 0.0;
};

} // namespace haylen::ui
