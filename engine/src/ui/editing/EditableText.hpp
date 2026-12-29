#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/input/ActionEvent.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "input/EditingKeys.hpp"
#include "text/CaretPlace.hpp"
#include "text/Editing.hpp"
#include "ui/ClampedScroll.hpp"
#include "ui/editing/LoupeSource.hpp"
#include "ui/editing/TextHandles.hpp"
#include "ui/editing/TextView.hpp"

namespace haylen::ui {

class Context;
class Painter;
class TextSession;

// A themed text field of one line, or of many lines that wrap at its width, over the document of `text::Editing` and the view of `TextView`, which the place that shows the field keeps for as long as the field lives. The keys and the text that the field hears while it edits wait until it draws next, where it applies them in the order they came, together with the presses of the mouse and the finger, the edits of the native field of the platform through the text session, and the commands of an edit menu. What the field shows lands in a look that its node paints: the field and its text into the paint of the node, the selection and the caret into their layers and the scroll bar into its highlight, so a caret that blinks records only its layer.
class EditableText final : public LoupeSource {
  public:
    // The scroll of the lines of a field of many lines, and its scroll bar, which shows while its text is taller than its area when the app asks for it.
    struct Scrolling {
        ClampedScroll lines;
        Scrollbar bar;
        bool barWanted = false;
        std::optional<ScrollPhysics> physics;
    };

    struct Options {
        std::string_view placeholder{};
        platform::TextInput::Options input;
        bool focus = false;
        float reserveStart = 0.0F;
        float reserveEnd = 0.0F;

        // The padding of the style of the node, which keeps the text inside the field while the surface, the presses and the focus ring take its whole box.
        math::Insets padding{};

        // The characters that the field takes, or every one without a set.
        std::shared_ptr<const text::CharacterSet> allowed{};

        // Centers the text of a field of one line while it fits the area, such as the value of a number field between its buttons.
        bool centered = false;

        // Shows the text as one that the field does not take, such as a color that does not parse, with the border and the text in the colors of danger.
        bool invalid = false;

        // The scroll of a field of many lines, which every field of many lines has.
        Scrolling* scrolling = nullptr;

        // Whether a field of one line leads a list that its owner draws, such as the commands that it finds, so the up and down keys and actions move through the list while the field edits, the caret stays, and the accept of a gamepad or a remote submits the field as its return key does.
        bool leadsList = false;
    };

    // What a field shows, in the coordinates its node paints in: the surface, the area that clips the text and fades it while lines continue past it, the text or the placeholder with the blocks of its paragraphs below the origin, the underlines of the text that an input method composes, the boxes of the selection and the caret while it shows. The offset moves those coordinates to the UI coordinates the field ran in, where its scroll bar lies.
    struct Look {
        Theme::Surface surface = Theme::Surface::Field;
        bool focused = false;
        bool invalid = false;
        math::Rect2D bounds;
        math::Rect2D inner;
        std::optional<graphics2d::Renderer2D::Fade> fade;
        text::Style style;
        std::string text;
        std::vector<TextView::Block> paragraphs;
        bool placeholder = false;
        math::Vec2 origin;
        std::vector<math::Rect2D> composition;
        float compositionWidth = 0.0F;
        bool barShown = false;
        Scrollbar::Look bar;
        std::vector<math::Rect2D> selection;
        std::optional<math::Rect2D> caret;
        math::Vec2 offset;
    };

    // What the person did to the field in a frame, and which parts of its look changed: the field, which its node paints again, the scroll bar, which its highlight paints, and the selection and the caret, whose layers it records again. A cancel is the escape key, the cancel of a gamepad or the cancel of the native field of the platform, which ends the editing and brings back the text the field had when the editing started. The editing ends with a submit, a cancel, a press outside the field and the focus that moves to another control.
    struct Result {
        bool changed = false;
        bool submitted = false;
        bool cancelled = false;
        bool ended = false;
        bool fieldChanged = false;
        bool barChanged = false;
        bool selectionChanged = false;
        bool caretChanged = false;

        // The characters that the field left out of what the person typed or pasted, since it does not take them.
        std::string refused{};

        // The rows that the person moved down by in the list that the field leads, or up below zero.
        int listSteps = 0;

        // The item of the field, which its focus target and the element of a screen reader take.
        ItemStack::Id item = 0;
    };

    // A press that asks the field to edit or moves its caret: where a mouse went down with the clicks of its series, a finger tapped or a finger held still long enough to select the word there.
    struct EditingPress {
        math::Vec2 position;
        int clicks = 1;
        bool finger = false;
        bool word = false;
        double startTime = 0.0;
    };

    // A mouse that moves this far with its button down drags a selection.
    static constexpr float kMouseDragDistance = 6.0F;

    // How fast a selection that the mouse drags past an edge scrolls the text, in UI units per second for each unit that the pointer lies past the edge.
    static constexpr float kDragScrollRate = 10.0F;

    // How far a point lies past the edges of an area on each axis, zero inside it.
    [[nodiscard]] static math::Vec2 getDistancePast(math::Vec2 point, const math::Rect2D& area) noexcept;

    EditableText() = default;
    EditableText(EditableText&&) = default;
    EditableText& operator=(EditableText&&) = default;

    // Hear a key, text or a navigation action while the node of the field has the focus, and return whether the field takes it. The field takes only while it edits: the keys that edit the text by the conventions of the system, the return key and escape, the characters it types, and the cancel of a gamepad. A field that leads a list also takes the up and down actions. While the native field of the platform edits the text, the field takes the keys that the native field answers and leaves the text to it. Tab and the other keys go on to the focus.
    bool handleKey(const KeyEvent& event);
    bool handleText(const TextEvent& event);
    bool handleAction(const ActionEvent& event);

    // Runs the field in bounds in UI coordinates over the value that its owner keeps, and keeps what it shows in the look, moved by the offset from the coordinates the node paints in to UI coordinates. A value that the owner changed since the last frame replaces the text with a new history.
    Result update(Context& context, const math::Rect2D& bounds, math::Vec2 offset, std::string& value, const Options& options);

    // Whether the field edits since it last drew.
    [[nodiscard]] bool isEditing() const noexcept {
        return editingNow;
    }

    // The selection of the text as the field shows it, which means a place of the person only while the field edits.
    [[nodiscard]] const text::Selection& getSelection() const noexcept {
        return editing.getSelection();
    }

    // The selection of a field that edits, and nothing otherwise, which the field that takes its place starts its editing with while its text holds it.
    [[nodiscard]] std::optional<text::Selection> getEditedSelection() const;
    void keepSelection(std::optional<text::Selection> value) noexcept {
        keptSelection = std::move(value);
    }

    [[nodiscard]] const Look& getLook() const noexcept {
        return look;
    }

    // Writes the text that the field shows, which is one bullet for every character of a secret, and how screen readers move through it with its selection, into the value and the runs of an element.
    void describeText(platform::AccessibilityElement& element) const;

    // Paints the field with its text inside the clip and the fade of its area, with the selection layer of its node under the text and the caret layer over it.
    void paint(Painter& painter, Context& context) const;

    // Paints a field that no node keeps, such as one inside a popup, with its selection and its caret in the same list.
    void paintAlone(Painter& painter, Context& context) const;
    void paintSelection(Painter& painter, Context& context) const;
    void paintCaret(Painter& painter, Context& context) const;

    // Paints the scroll bar of a field of many lines while it shows.
    void paintBar(Painter& painter, Context& context) const;

    // The loupe of touch editing magnifies the field as `paintAlone` paints it.
    [[nodiscard]] math::Vec2 getLoupeOffset() const noexcept override {
        return look.offset;
    }
    void paintLoupe(Painter& painter, Context& context) const override;

    // Returns the distance from the top of a field of the size to the baseline of its first line, which follows the font and not the text, so the baseline stays while the person types.
    [[nodiscard]] static float getBaseline(Context& context, math::Vec2 size, const Options& options);

    // Where the press of a field asks it to edit or moves its caret: a mouse where it went down, a finger where it tapped or where it held still long enough, or nothing.
    [[nodiscard]] static std::optional<EditingPress> findEditingPress(const Context& context, ItemStack::Id id);

    // Where a finger presses a field that edits already: where it tapped, with the taps of its series, so a finger that scrolls leaves the caret and the selection as they are, or the word it held still on, once for the press that started at another moment than `wordPress`. The presses of the mouse act as they go down and come from the pointer of the frame.
    [[nodiscard]] static std::optional<EditingPress> findFingerPress(const Context& context, ItemStack::Id id, double wordPress);

    // Whether a caret that last moved at `moved` shows at `now`: it shows through a short pause after every change, then for a part of every cycle of its blink, the way the caret of every system blinks.
    [[nodiscard]] static bool isCaretShown(double now, double moved) noexcept;

    // The seconds from `now` until a caret that last moved at `moved` shows or hides again, which is the next frame that the caret needs.
    [[nodiscard]] static double getCaretWait(double now, double moved) noexcept;

  private:
    static constexpr double kBlinkCycle = 1.2;
    static constexpr double kBlinkShown = 0.8;
    static constexpr double kBlinkPause = 0.3;

    // An input that the field heard since it last drew, which it applies in order as it draws: a command of the keys, a character that a key typed, the return key of a field of one line and a cancel.
    struct Step {
        enum class Kind : std::uint8_t {
            Command,
            Character,
            Submit,
            Cancel,
        };

        Kind kind = Kind::Command;
        text::Editing::Command command = text::Editing::Command::MoveLeft;
        bool extend = false;
        char32_t character = 0;
    };

    // Where the parts of a field lie inside its bounds: the frame of its surface and the area of its scroll bar inside it, the inner box that leaves the lane of the bar, and the area its text lays out in.
    struct Geometry {
        math::Insets frame;
        math::Rect2D barArea;
        math::Rect2D inner;
        math::Rect2D area;
    };

    // The caret keeps this far from the edges of the field while the text scrolls under it.
    static constexpr float kCaretMargin = 2.0F;

    [[nodiscard]] static Geometry place(Context& context, const math::Rect2D& bounds, Theme::Surface surface, const Options& options, bool multiline, bool barShown);
    [[nodiscard]] static text::Style getTextStyle(Context& context, const Geometry& geometry, bool multiline);
    static void paintField(Painter& painter, Context& context, const Look& shown, bool alone);
    static void paintSelection(Painter& painter, Context& context, const Look& shown);
    static void paintCaret(Painter& painter, Context& context, const Look& shown);

    // Returns the top-left of the text block in the area, in its middle while a centered line fits it and otherwise aligned where its direction starts, and moved by the scroll.
    [[nodiscard]] static math::Vec2 getOrigin(math::Vec2 size, const math::Rect2D& area, math::Vec2 scroll, bool rightToLeft, bool multiline, bool centered);
    [[nodiscard]] static float getTop(float height, const math::Rect2D& area, bool multiline) noexcept;
    [[nodiscard]] static bool isCentered(math::Vec2 size, const math::Rect2D& area, bool multiline, bool centered) noexcept;

    // Moves the scroll so the caret stays inside the area, without leaving room at an end the text does not fill.
    static void bound(math::Vec2& scroll, math::Vec2 size, const math::Rect2D& area, float cover, bool rightToLeft, bool multiline);
    static void follow(math::Vec2& scroll, math::Vec2 size, const math::Rect2D& caret, const math::Rect2D& area, float cover, bool rightToLeft, bool multiline);

    // Returns what the edit menu of a field points at in UI coordinates: the boxes of its selection together, or its caret without a selection.
    [[nodiscard]] static math::Rect2D getMenuTarget(const Look& shown, const math::Rect2D& caret);

    // Starts the editing of the field and gives it the focus, as a press of the pointer does when `pressed` and as the navigation or the app does otherwise.
    void begin(Context& context, ItemStack::Id id, const math::Rect2D& bounds, std::string_view value, bool pressed);
    void end(Context& context);

    // Applies the presses of the pointer, the handles of touch editing and the menu of a right click to the field being edited.
    void press(Context& context, const math::Rect2D& bounds, const std::optional<EditingPress>& pressed, std::optional<math::Vec2> menuPoint, bool menuStarts);

    // Applies the inputs that wait in order, and returns whether one submitted the field or cancelled its editing.
    void applySteps(Context& context, bool& submitted, bool& cancelled);

    // Runs the commands that the person asked of the native field: the moves by rows, in the text or in the list that the field leads, and undo and redo.
    void runNativeCommands(Context& context, TextSession& session);

    // Brings back the text the field had when the editing started, as a cancel does.
    void restore(Context& context);

    // Notes the result of an edit: what changed for the platform and the blink, the handles that typing hides, and the text that a copy or a cut put on the clipboard.
    void note(Context& context, const text::Editing::Result& result);

    // The positions of the document as the view counts them, in code points, and back.
    [[nodiscard]] std::size_t toView(std::size_t offset) const;
    [[nodiscard]] text::CaretPlace toView(const text::Selection::Range& range) const;
    [[nodiscard]] std::size_t toDocument(std::size_t position) const;

    // The position of the document under a point in UI coordinates.
    [[nodiscard]] text::CaretPlace hitTest(math::Vec2 point) const;

    // Puts the text that a screen reader asked for in place of its characters, through the editing while the field edits and into the value otherwise, and returns whether the value changed.
    [[nodiscard]] bool replaceForReader(Context& context, std::string& value, std::pair<std::uint32_t, std::uint32_t> characters, std::string_view text);

    // Starts the editing for a selection that a screen reader asked for and places it.
    void selectForReader(Context& context, ItemStack::Id id, const math::Rect2D& bounds, std::string_view value, std::pair<std::uint32_t, std::uint32_t> characters);

    // Returns the scroll of the text in this frame, from the wheel, a finger, the caret of a field being edited and the scroll bar.
    [[nodiscard]] math::Vec2 scrollText(Context& context, ItemStack::Id id, const math::Rect2D& bounds, const Options& options, const Geometry& geometry, float overflow, bool barShown);

    // Keeps what the field shows in the look and returns whether its parts changed.
    [[nodiscard]] bool keepText(Context& context, std::string_view placeholder, bool centered, math::Vec2 offset);
    [[nodiscard]] bool keepSelection(Context& context, math::Vec2 offset);
    [[nodiscard]] bool keepCaret(Context& context, TextSession& session, math::Vec2 offset);
    [[nodiscard]] bool keepComposition(Context& context, const TextSession& session, ItemStack::Id id, math::Vec2 offset);
    void placeHandles(TextSession& session, ItemStack::Id id, const Geometry& geometry);

    text::Editing editing;
    TextView view;
    Look look;
    std::vector<Step> steps;
    std::vector<TextView::Block> shownBlocks;

    // The runs of the text that a selection of a screen reader counts its characters in, which keep their storage from request to request.
    platform::AccessibilityElement::TextRuns selectionRuns;

    // The value that the field last took from its owner or gave it, which tells a change of the owner.
    std::string kept;

    // The text the field had when the editing started, which a cancel brings back.
    std::string original;

    // What the field ran with in the frame it last drew, which the keys it hears before the next frame read.
    ItemStack::Id item = 0;
    input::EditingKeys::Convention keys = input::EditingKeys::Convention::Standard;
    bool editingNow = false;
    std::optional<text::Selection> keptSelection;
    bool multiline = false;
    bool leadsList = false;
    bool nativeInput = false;

    // Whether the field holds a password, also while it shows it, whose history goes once the editing ends.
    bool secure = false;

    // The rows that the up and down keys and actions moved by in the list of the field since it last drew.
    int listSteps = 0;

    // The direction in which a gamepad or a remote left the field since it last drew.
    std::optional<FocusDirection> leaving;

    // Whether the accept of a gamepad or a remote ended the editing of a field of many lines since it last drew.
    bool finishing = false;

    // Whether the keyboard that a TV shows for the field covers the screen, whose keys take the directions of the remote until it closes.
    bool systemKeyboard = false;

    // Where the text lies in this frame in UI coordinates, its scroll from the frames before and the edge where the placeholder of an empty field starts reading.
    math::Rect2D area;
    math::Vec2 origin;
    math::Vec2 scroll;

    // While the mouse drags a selection, how far the pointer lies past the edges of the area, which scrolls the text instead of the caret.
    std::optional<math::Vec2> dragged;
    std::optional<float> placeholderEdge;
    bool rightToLeft = false;
    bool overflowed = false;

    // Whether the field changed its text or its selection in this frame, which the platform hears as a change of its field, whether it changed its text in this frame, which its owner takes, whether the document changed since the view laid it out, and when the caret last moved, which starts its blink again.
    bool changedThisFrame = false;
    bool textChanged = false;
    bool viewStale = false;
    double blinkStart = 0.0;

    // When the press that a finger held still on the field being edited started, which selects the word under it once.
    double wordPress = -1.0;

    // The time of the frame the field last drew, which joins quick edits of one kind into one step of undo.
    double now = 0.0;
};

} // namespace haylen::ui
