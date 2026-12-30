#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/KeyState.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "input/EditingKeys.hpp"
#include "text/Editing.hpp"
#include "text/EditingWindow.hpp"
#include "ui/editing/LateEdit.hpp"
#include "ui/editing/LoupeSource.hpp"
#include "ui/editing/TextHandles.hpp"

namespace haylen::ui {

// Keeps the focused text field of the UI in step with the native field of the platform. The UI publishes the field with a revision that grows only when the UI itself changes the text or the selection, and the field applies the edits of the native field as it draws. An edit that answers a revision that the UI replaced meanwhile, such as a letter typed right after an arrow, keeps its distance from the caret, so it lands where the UI moved it and nothing that the person typed is lost. Nothing is published while the input method composes, so a composition is never interrupted. The native field holds a window of the text around the main range, the whole text of a field of usual length, so a long document never crosses to the platform whole: the window follows the main range when the UI moves it, grows and shrinks with the edits of the platform, and moves between compositions once the main range nears an edge of the window inside the text. Rectangles are in UI coordinates unless they cross to the platform, which works in framebuffer pixels.
class TextSession final {
  public:
    // The edit menu that the UI shows itself where the system has none: the field it edits, the selection or the point it opens at in UI coordinates, whether a mouse opened it at that point, and its commands.
    struct EditMenu {
        ItemStack::Id field = 0;
        math::Rect2D target;
        bool atPoint = false;
        std::vector<platform::TextInput::EditCommand> commands;
    };

    // A text that a screen reader puts in place of the characters from `start` to `end` of the text runs of a field.
    struct Replacement {
        std::uint64_t field = 0;
        std::uint32_t start = 0;
        std::uint32_t end = 0;
        std::string text;
    };

    TextSession(platform::TextInput& platformInput, const KeyState& keyState) : input(platformInput), keys(keyState) {}
    ~TextSession();

    TextSession(const TextSession&) = delete;
    TextSession& operator=(const TextSession&) = delete;

    void receiveEdit(platform::TextInput::Edit edit);

    // Keeps a value that the system filled into a field of a form. The field being edited takes it as an edit of its native field, and another field takes it when it draws next.
    void receiveAutofill(platform::TextInput::Edit edit);

    // Replaces the text of a field that does not edit with the value that the system filled into it, and returns whether it did.
    [[nodiscard]] bool takeAutofill(ItemStack::Id id, std::string& value);

    // Keeps a submit, cancel or dismiss of the platform for the focused field until its editor applies it, and a move of the caret, an undo or a redo among the edits of the native field, in the order they came.
    void receiveAction(platform::TextInput::Action value);

    // Keeps a command of an edit menu for the field being edited, which it carries out as it draws next: cut and copy put the selection on the clipboard, and the cut takes it out of the text, while select all selects the whole text. A secret field hands nothing to the clipboard.
    void receiveCommand(platform::TextInput::EditCommand value) noexcept {
        command = value;
    }

    // Keeps the text of the clipboard that a paste of an edit menu read for a field, which replaces the selection of the field as it draws next while the field still edits. A field of one line takes the text without its line breaks.
    void receivePaste(std::uint64_t field, std::string value);

    // Keeps a selection that a screen reader asked of a field, from the character `start` to the character `end` of its text runs, which the field takes as it draws next and starts its editing for.
    void requestSelection(std::uint64_t field, std::uint32_t start, std::uint32_t end) noexcept {
        selectionRequest = SelectionRequest{.field = field, .start = start, .end = end};
    }

    // Returns the selection that a screen reader asked of the field, once.
    [[nodiscard]] std::optional<std::pair<std::uint32_t, std::uint32_t>> takeSelection(ItemStack::Id id) noexcept;

    // Keeps a text that a screen reader puts in a field, which the field takes as it draws next, whether it edits or not.
    void requestReplacement(Replacement value) {
        replacement = std::move(value);
    }

    // Returns the text that a screen reader put in the field, once.
    [[nodiscard]] std::optional<Replacement> takeReplacement(ItemStack::Id id) noexcept;

    // Moves the editing to the next field of the form of the field being edited, or to the next field outside every form, in the order the fields drew in the last frame, and returns whether there is one.
    [[nodiscard]] bool focusNextField();

    // Returns whether the field takes the focus that `focusNextField` moved to it, once.
    [[nodiscard]] bool takeFocus(ItemStack::Id id) noexcept;

    // Asks for the edit menu of the field being edited, at a point for a mouse or over the selection for a finger. It shows at the end of the frame, once the field placed its selection, through the edit menu of the system, or through the one of the UI where the system has none.
    void requestEditMenu(std::optional<math::Vec2> point) noexcept {
        menuRequest = MenuRequest{.point = point};
    }

    // Returns whether the field asked for the edit menu in this frame, which it then points at its selection with `placeEditMenu`.
    [[nodiscard]] bool isEditMenuRequested(ItemStack::Id id) const noexcept {
        return menuRequest.has_value() && id == active;
    }

    // Points the edit menu that the field asked for at its selection, or its caret without one, in UI coordinates.
    void placeEditMenu(const math::Rect2D& selection) noexcept;

    // The edit menu that the UI shows itself, while the system has none for the field.
    [[nodiscard]] const std::optional<EditMenu>& getEditMenu() const noexcept {
        return editMenu;
    }

    // Closes the edit menu of the UI, as a command that the person picked in it does.
    void closeEditMenu() noexcept {
        editMenu.reset();
        editMenuArea = {};
    }

    // Records where the edit menu of the UI draws, in UI coordinates, whose presses neither end nor move the editing.
    void setEditMenuArea(const math::Rect2D& area) noexcept {
        editMenuArea = area;
    }

    // Takes the area the on-screen keyboard covers, which the platform reports at every step of the animation of the keyboard, so the UI moves with it.
    void setKeyboardFrame(const math::Rect2D& frame) noexcept {
        keyboardMoved = keyboardMoved || frame != keyboard;
        keyboard = frame;
    }

    // Whether the fields lie on the window, where the platform finds them by their place, which the fields of a surface of the UI do not, so the platform edits them without a place and the edit menu of the UI serves them.
    void setOnWindow(bool value) noexcept {
        onWindow = value;
    }

    // The area of the screen that the on-screen keyboard covers in UI units, empty while it is hidden.
    [[nodiscard]] const math::Rect2D& getKeyboardFrame() const noexcept {
        return keyboard;
    }

    // Starts a frame over the visible area, whose origin is the origin of UI coordinates, at the design units one UI unit spans, with the slop that a press travels before it scrolls instead of tapping, in UI units, and moves the UI to the offset that keeps the focused field above the keyboard: at once while the keyboard moves, so the UI follows its animation, and gliding when the focus moves to another field over a keyboard that stays. The UI holds its place while `pressed`, so a press that ends the editing, such as a tap on a send button next to the field, releases over the control it pressed.
    void beginFrame(const graphics::Viewport& frameViewport, float uiScale, float dragSlop, float deltaSeconds, bool pointerDown);

    // Whether the UI still glides toward the offset that keeps the focused field above the keyboard.
    [[nodiscard]] bool isLifting() const noexcept {
        return keyboardLift != keyboardTarget;
    }

    // Declares a text field drawn this frame before it edits, with the pane it draws into and the keyboard lift that moved it up from where its GUI laid it out. A field that `typesTabs` takes the tab key of the native field as an action, and the key moves the focus on from every other field.
    void addField(ItemStack::Id id, std::optional<Panes::Id> pane, const math::Rect2D& bounds, float lift, const platform::TextInput::Options& options, bool typesTabs = false);

    // Whether a key that the UI reads itself, or an action of the native field, leaves the field being edited: escape, the return key of a field of one line, and tab unless the field types it.
    [[nodiscard]] bool isLeftBy(const KeyEvent& event) const noexcept;
    [[nodiscard]] bool isLeftBy(const TextEvent& event) const noexcept;

    // Returns the characters that the native field still added to the field that edited before the one that edits now, such as a letter typed right after tab, before the native field heard of the next field. They belong to the field that edits now.
    [[nodiscard]] std::u32string takeLateTyping(const platform::TextInput::Edit& edit);

    // Whether the field being edited types the tab key.
    [[nodiscard]] bool isTypingTabs() const noexcept {
        return typesTabs;
    }

    // Keeps the text that a field declared in this frame holds once it drew, which the platform hears with the fields on screen.
    void setFieldText(ItemStack::Id id, std::string_view value);

    // Groups the fields drawn until `leaveForm` in a form, so the platform fills them together and keeps what they hold when the form is sent. Returns the form that held the fields before, which `leaveForm` brings back.
    [[nodiscard]] std::uint64_t enterForm(std::uint64_t id) noexcept {
        return std::exchange(currentForm, id);
    }
    void leaveForm(std::uint64_t previous) noexcept {
        currentForm = previous;
    }

    // Records the form of a field that the person submitted, which the platform hears at the end of the frame, after the fields on screen with the text they hold, so it offers to keep what the fields of the form hold.
    void submit(ItemStack::Id id);

    // Returns whether a field of the form was submitted in this frame.
    [[nodiscard]] bool isSubmitted(std::uint64_t id) const noexcept {
        return id != 0 && id == submittedForm;
    }

    // Keeps the field being edited in step with the native field as it draws, once the field applied what the person did to it in the frame, which `changed` tells: applies the edits of the native field up to the next command that `takeNativeCommand` hands out, and the paste and the command of an edit menu that wait for it. Returns what they changed, with the text that a cut or a copy hands the clipboard.
    text::Editing::Result synchronize(ItemStack::Id id, text::Editing& editing, bool changed, double time);

    // Returns the next command that the person asked of the native field and that the UI carries out, a move of the caret between the rows, an undo or a redo, once `synchronize` applied the edits before it. The field runs it on the text as it shows and then synchronizes again. A command while nothing waits is nothing.
    [[nodiscard]] std::optional<input::EditingKeys::Binding> takeNativeCommand(ItemStack::Id id);

    // Applies the edits of the native field that still wait to a field whose editing ends in this frame, such as the letters typed just before Tab, also after the field changed its text itself, with each undo and redo in its place, and drops the moves between the rows.
    text::Editing::Result takeLastEdit(ItemStack::Id id, text::Editing& editing, bool changed, double time);

    // Records that the player pressed the focused field, which the platform hears as a change of the field, so a field whose keyboard hid shows it again, as a tap on a native field does.
    void notePress() noexcept {
        pressed = true;
    }

    // Records where the field being edited shows its caret once it drew.
    void setCaret(const math::Rect2D& caret) noexcept {
        caretRect = caret;
    }
    [[nodiscard]] const math::Rect2D& getCaretRect() const noexcept {
        return caretRect;
    }

    // The handles and the loupe of touch editing, which follow the field being edited.
    [[nodiscard]] TextHandles& getHandles() noexcept {
        return handles;
    }
    [[nodiscard]] const TextHandles& getHandles() const noexcept {
        return handles;
    }

    // Places the handles of the field being edited as it draws in this frame, with the field that the loupe shows magnified, which lasts until the frame ends.
    void placeHandles(ItemStack::Id id, const TextHandles::Field& field, const LoupeSource& source);

    // The field whose handles show in this frame, or null.
    [[nodiscard]] const LoupeSource* getLoupeSource() const noexcept {
        return loupeSource;
    }

    // The pane that the field being edited drew into, which its handles and its edit menu draw right over.
    [[nodiscard]] std::optional<Panes::Id> getFieldPane() const noexcept {
        return fieldPane;
    }

    // Whether a press at a point goes to a handle or to the edit menu of the UI, so it neither ends nor moves the editing.
    [[nodiscard]] bool isOnEditingControl(math::Vec2 point) const {
        return (handles.isShown() && handles.hitTest(point).has_value()) || (editMenu && editMenuArea.contains(point));
    }

    // Publishes the focused field and the fields on screen to the platform at the end of the frame, and ends editing without a focused field.
    void publish();

    [[nodiscard]] bool isActive() const noexcept {
        return activeThisFrame;
    }
    [[nodiscard]] bool isNativeEditing() const noexcept {
        return active != 0 && input.isNative();
    }

    // Whether a field that a key, a gamepad or a remote opens starts with the caret after its text, as the fields of the system do on a TV, instead of selecting it.
    [[nodiscard]] bool isOpenedAtEnd() const noexcept {
        return input.isOpenedAtEnd();
    }
    [[nodiscard]] ItemStack::Id getActiveField() const noexcept {
        return active;
    }
    [[nodiscard]] const math::Rect2D& getFieldBounds() const noexcept {
        return bounds;
    }
    [[nodiscard]] const platform::TextInput::Options& getOptions() const noexcept {
        return options;
    }

    // Hands the editor of a field the next action waiting for it, in the order they came.
    [[nodiscard]] std::optional<platform::TextInput::Action> takeAction(ItemStack::Id id);

    // Returns the code point range of the text of the field that the input method composes, or nothing when it composes nothing there.
    [[nodiscard]] std::optional<std::pair<int, int>> getComposition(ItemStack::Id id) const;

    // Returns the code point of the text of the focused field where its caret stands.
    [[nodiscard]] int getCaret() const noexcept {
        return windowStart + selectionEnd;
    }

    // The part of the text that the native field holds.
    [[nodiscard]] const text::EditingWindow& getWindow() const noexcept {
        return window;
    }

    // How far up the UI moves so the focused field stays above the on-screen keyboard.
    [[nodiscard]] float getKeyboardOffset() const noexcept {
        return keyboardOffset;
    }

  private:
    struct SelectionRequest {
        std::uint64_t field = 0;
        std::uint32_t start = 0;
        std::uint32_t end = 0;
    };

    // An edit menu that the field being edited asked for, at the point of a mouse or over the selection of a finger, with the target that the field gave it once it placed its selection.
    struct MenuRequest {
        std::optional<math::Vec2> point;
        std::optional<math::Rect2D> target{};
    };

    struct Entry {
        ItemStack::Id id = 0;
        math::Rect2D bounds;
        float lift = 0.0F;
        platform::TextInput::Options options;
        std::uint64_t form = 0;
        bool typesTabs = false;
        std::optional<Panes::Id> pane;
    };

    // The revisions whose edits may still arrive after the UI replaced them.
    static constexpr std::size_t kMaxBases = 16;
    static constexpr float kKeyboardMargin = 16.0F;
    static constexpr float kKeyboardSpeed = 14.0F;

    // The code points that the window keeps on each side of the main range where the text goes on past the window, so the person reaches past its edge through the native field without waiting for the UI.
    static constexpr std::size_t kWindowMargin = text::EditingWindow::kMaxCodePoints / 4;

    // Every session of the process draws its revisions from one sequence, so an edit made for an app that restarted never matches the field of the new one.
    static std::uint64_t lastRevision;

    [[nodiscard]] static text::Editing::Command toCommand(platform::TextInput::EditCommand command) noexcept;

    // Applies the edits that came before the next command.
    text::Editing::Result takeEdits(text::Editing& editing, double time);

    // Puts the text and the selection that the native field reported into the window of the field, at the selection of the UI when it moved since the revision that the edit answers.
    text::Editing::Result takeEdit(text::Editing& editing, platform::TextInput::Edit edit, double time);

    // Takes the text and the selection that the UI changed itself, as a revision of its own.
    void advance(text::Editing& editing);
    void startRevision(text::Editing& editing);
    void keepBase(LateEdit::Base base);

    // Carries out the paste and the command of an edit menu that wait for the field being edited.
    [[nodiscard]] text::Editing::Result runCommand(text::Editing& editing, double time);
    // Keeps the window around the main range, at once when `placed` tells that the UI moved the text or the selection, and otherwise after the edit of the platform, which changed only the window.
    void keepText(const text::Editing& editing, bool placed);
    void takeBack(const std::string& typed) noexcept;
    void keepPublished(const math::Rect2D& fieldBounds, const math::Rect2D& caret);
    [[nodiscard]] bool isNearWindowEdge(const text::Document& document, const text::Selection::Range& range) const;
    void showEditMenu();
    void hideEditMenus();

    [[nodiscard]] bool isOpenedByAHeldPress() const;
    [[nodiscard]] math::Rect2D toFramebuffer(const math::Rect2D& rect) const noexcept;
    void publishVisibleFields();
    void noteFollowing();

    // Keeps what the native field holds of the field that stops editing.
    void keepLeft();

    platform::TextInput& input;
    const KeyState& keys;
    graphics::Viewport viewport;
    math::Vec2 origin;
    float scale = 1.0F;
    float slop = 0.0F;
    std::vector<Entry> fields;
    std::vector<std::string> fieldTexts;
    std::vector<platform::TextInput::Field> visibleFields;
    std::vector<platform::TextInput::Field> sentFields;
    float sentTapSlop = 0.0F;
    bool onWindow = true;
    std::optional<platform::TextInput::Field> published;
    std::vector<std::variant<platform::TextInput::Edit, input::EditingKeys::Binding>> incoming;
    std::vector<LateEdit::Base> bases;
    std::optional<SelectionRequest> selectionRequest;
    std::optional<Replacement> replacement;
    std::vector<platform::TextInput::Edit> autofills;
    TextHandles handles;
    const LoupeSource* loupeSource = nullptr;
    std::vector<platform::TextInput::Action> actions;
    std::optional<platform::TextInput::EditCommand> command;
    std::optional<std::string> pasted;
    ItemStack::Id focusTarget = 0;

    // The field that edited in the last frame with the field after it, or 0 for the last one of its form.
    std::pair<ItemStack::Id, ItemStack::Id> following;
    std::optional<MenuRequest> menuRequest;
    std::optional<EditMenu> editMenu;
    math::Rect2D editMenuArea;
    bool systemMenuShown = false;
    ItemStack::Id active = 0;
    bool activeThisFrame = false;
    bool typesTabs = false;

    // The field that edited before, with the text that the native field had in place for it.
    ItemStack::Id leftField = 0;
    LateEdit::Base left;

    // The field whose native input another editor took, such as the field of a plugin, which publishes nothing until it stops editing.
    ItemStack::Id yielded = 0;
    bool pressed = false;
    std::uint64_t revision = 0;
    std::uint64_t textRevision = 0;
    std::string text;
    text::EditingWindow window;
    std::size_t windowedSize = 0;
    int windowStart = 0;
    bool selectsAll = false;
    int selectionStart = 0;
    int selectionEnd = 0;
    bool selectionBackward = false;
    int compositionStart = -1;
    int compositionEnd = -1;
    math::Rect2D bounds;
    float fieldLift = 0.0F;
    std::optional<Panes::Id> fieldPane;
    math::Rect2D caretRect;
    platform::TextInput::Options options;
    std::uint64_t form = 0;
    std::uint64_t currentForm = 0;
    std::uint64_t submittedForm = 0;
    math::Rect2D keyboard;
    bool keyboardMoved = false;
    float keyboardLift = 0.0F;
    float keyboardTarget = 0.0F;
    float keyboardOffset = 0.0F;
};

} // namespace haylen::ui
