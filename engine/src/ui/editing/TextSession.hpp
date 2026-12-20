#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextInput.hpp"
#include "ui/editing/TextEditor.hpp"
#include "ui/editing/TextHandles.hpp"

namespace haylen::ui {

// Keeps the focused text field of the UI in step with the native field of the platform. The UI publishes the field with a revision that grows only when the UI itself changes the text or the selection, and applies an edit of the native field inside the ImGui callback of the field when the edit answers the current revision. Nothing is published while the input method composes, so a composition is never interrupted. Rectangles are in UI coordinates unless they cross to the platform, which works in framebuffer pixels.
class TextSession final {
  public:
    explicit TextSession(platform::TextInput& platformInput) : input(platformInput) {}
    ~TextSession();

    TextSession(const TextSession&) = delete;
    TextSession& operator=(const TextSession&) = delete;

    void receiveEdit(platform::TextInput::Edit edit);

    // Keeps a value that the system filled into a field of a form. The field being edited takes it as an edit of its native field, and another field takes it when it draws next.
    void receiveAutofill(platform::TextInput::Edit edit);

    // Replaces the text of a field that does not edit with the value that the system filled into it, and returns whether it did.
    [[nodiscard]] bool takeAutofill(ImGuiID id, std::string& value);

    // Keeps a submit, cancel or dismiss of the platform for the focused field until its editor applies it.
    void receiveAction(platform::TextInput::Action value) noexcept {
        action = value;
    }

    // Takes the area the on-screen keyboard covers, which the platform reports at every step of the animation of the keyboard, so the UI moves with it.
    void setKeyboardFrame(const math::Rect& frame) noexcept {
        keyboardMoved = keyboardMoved || frame != keyboard;
        keyboard = frame;
    }

    // The area of the screen that the on-screen keyboard covers in UI units, empty while it is hidden.
    [[nodiscard]] const math::Rect& getKeyboardFrame() const noexcept {
        return keyboard;
    }

    // Starts a frame over the visible area, whose origin is the origin of UI coordinates, at the design units one UI unit spans, with the slop that a press travels before it scrolls instead of tapping, in UI units, and moves the UI to the offset that keeps the focused field above the keyboard: at once while the keyboard moves, so the UI follows its animation, and gliding when the focus moves to another field over a keyboard that stays. The UI holds its place while `pressed`, so a press that ends the editing, such as a tap on a send button next to the field, releases over the control it pressed.
    void beginFrame(const graphics::Viewport& frameViewport, float uiScale, float dragSlop, float deltaSeconds, bool pointerDown);

    // Whether the UI still glides toward the offset that keeps the focused field above the keyboard.
    [[nodiscard]] bool isLifting() const noexcept {
        return keyboardLift != keyboardTarget;
    }

    // Declares a text field drawn this frame before its `InputText` call, whose callback synchronizes it, with the keyboard lift that moved it up from where its GUI laid it out.
    void addField(ImGuiID id, const math::Rect& bounds, float lift, const platform::TextInput::Options& options);

    // Keeps the text that a field declared in this frame holds once it drew, which the platform hears with the fields on screen.
    void setFieldText(ImGuiID id, std::string_view value);

    // Groups the fields drawn until `leaveForm` in a form, so the platform fills them together and keeps what they hold when the form is sent. Returns the form that held the fields before, which `leaveForm` brings back.
    [[nodiscard]] std::uint64_t enterForm(std::uint64_t id) noexcept {
        return std::exchange(currentForm, id);
    }
    void leaveForm(std::uint64_t previous) noexcept {
        currentForm = previous;
    }

    // Records the form of a field that the person submitted, which the platform hears at the end of the frame, after the fields on screen with the text they hold, so it offers to keep what the fields of the form hold.
    void submit(ImGuiID id);

    // Returns whether a field of the form was submitted in this frame.
    [[nodiscard]] bool isSubmitted(std::uint64_t id) const noexcept {
        return id != 0 && id == submittedForm;
    }

    // Applies an edit of the native field and publishes what ImGui changed, called from the ImGui callback of the focused field.
    void synchronize(ImGuiInputTextCallbackData& data);

    // Records that the player pressed the focused field, which the platform hears as a change of the field, so a field whose keyboard hid shows it again, as a tap on a native field does.
    void notePress() noexcept {
        pressed = true;
    }

    // Records that a field waits in this frame for the focus that a tap asked for, so the platform keeps editing the field that had it until the tapped field takes over, as the focus moves between native fields without closing the keyboard.
    void noteFocusRequest() noexcept {
        focusRequested = true;
    }

    // Records where the focused field shows its caret after its `InputText` call.
    void setCaret(const math::Rect& caret) noexcept {
        caretRect = caret;
    }
    [[nodiscard]] const math::Rect& getCaretRect() const noexcept {
        return caretRect;
    }

    // The handles and the loupe of touch editing, which follow the field being edited.
    [[nodiscard]] TextHandles& getHandles() noexcept {
        return handles;
    }
    [[nodiscard]] const TextHandles& getHandles() const noexcept {
        return handles;
    }

    // Places the handles of the field being edited as it draws in this frame, with the look that the loupe shows magnified, which lasts until the frame ends.
    void placeHandles(ImGuiID id, const TextHandles::Field& field, const TextEditor::Look& look);

    // The look of the field whose handles show in this frame, or null.
    [[nodiscard]] const TextEditor::Look* getHandleLook() const noexcept {
        return handleLook;
    }

    // Whether a press at a point goes to a handle, so it neither ends nor moves the editing.
    [[nodiscard]] bool isOnHandle(math::Vec2 point) const {
        return handles.isShown() && handles.hitTest(point).has_value();
    }

    // Publishes the focused field and the fields on screen to the platform at the end of the frame. Without a focused field, it publishes the plain keyboard when `plainKeyboard` asks for it and ends editing otherwise.
    void publish(bool plainKeyboard);

    [[nodiscard]] bool isActive() const noexcept {
        return activeThisFrame;
    }
    [[nodiscard]] bool isNativeEditing() const noexcept {
        return active != 0 && input.isNative();
    }
    [[nodiscard]] ImGuiID getActiveField() const noexcept {
        return active;
    }
    [[nodiscard]] const math::Rect& getFieldBounds() const noexcept {
        return bounds;
    }
    [[nodiscard]] const platform::TextInput::Options& getOptions() const noexcept {
        return options;
    }

    // Hands the editor of a field the action waiting for it. A cancel already brought back the text the field had when it took the focus.
    [[nodiscard]] std::optional<platform::TextInput::Action> takeAction(ImGuiID id);

    // Returns the code point range the input method composes in the field, or nothing when it composes nothing there.
    [[nodiscard]] std::optional<std::pair<int, int>> getComposition(ImGuiID id) const;

    // Returns the code point where the caret of the focused field stands.
    [[nodiscard]] int getCaret() const noexcept {
        return selectionEnd;
    }

    // How far up the UI moves so the focused field stays above the on-screen keyboard.
    [[nodiscard]] float getKeyboardOffset() const noexcept {
        return keyboardOffset;
    }

  private:
    struct Entry {
        ImGuiID id = 0;
        math::Rect bounds;
        float lift = 0.0F;
        platform::TextInput::Options options;
        std::uint64_t form = 0;
    };

    static constexpr float kKeyboardMargin = 16.0F;
    static constexpr float kKeyboardSpeed = 14.0F;

    // The keys and buttons that open the field that the focus is on, as the navigation of the UI reads them.
    static constexpr std::array<ImGuiKey, 4> kAcceptKeys{ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_Space, ImGuiKey_GamepadFaceDown};

    // Every session of the process draws its revisions from one sequence, so an edit made for an app that restarted never matches the field of the new one.
    static std::uint64_t lastRevision;

    // Cuts the text to the length limit in code points and returns whether it cut anything.
    [[nodiscard]] static bool limit(ImGuiInputTextCallbackData& data, int maxLength);
    static void apply(ImGuiInputTextCallbackData& data, const platform::TextInput::Edit& edit);
    [[nodiscard]] static std::pair<int, int> getSelection(const ImGuiInputTextCallbackData& data);

    [[nodiscard]] bool isOpenedByAHeldPress() const;
    [[nodiscard]] math::Rect toFramebuffer(const math::Rect& rect) const noexcept;
    void publishVisibleFields();

    platform::TextInput& input;
    graphics::Viewport viewport;
    math::Vec2 origin;
    float scale = 1.0F;
    float slop = 0.0F;
    std::vector<Entry> fields;
    std::vector<std::string> fieldTexts;
    std::vector<platform::TextInput::Field> visibleFields;
    std::vector<platform::TextInput::Field> sentFields;
    float sentTapSlop = 0.0F;
    std::optional<platform::TextInput::Field> published;
    std::optional<platform::TextInput::Edit> pending;
    std::vector<platform::TextInput::Edit> autofills;
    TextHandles handles;
    const TextEditor::Look* handleLook = nullptr;
    std::optional<platform::TextInput::Action> action;
    ImGuiID active = 0;
    bool activeThisFrame = false;
    bool focusRequested = false;
    bool pressed = false;
    std::uint64_t revision = 0;
    std::string text;
    std::string original;
    int selectionStart = 0;
    int selectionEnd = 0;
    int compositionStart = -1;
    int compositionEnd = -1;
    math::Rect bounds;
    float fieldLift = 0.0F;
    math::Rect caretRect;
    platform::TextInput::Options options;
    std::uint64_t form = 0;
    std::uint64_t currentForm = 0;
    std::uint64_t submittedForm = 0;
    math::Rect keyboard;
    bool keyboardMoved = false;
    float keyboardLift = 0.0F;
    float keyboardTarget = 0.0F;
    float keyboardOffset = 0.0F;
};

} // namespace haylen::ui
