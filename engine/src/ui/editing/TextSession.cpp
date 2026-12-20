#include "ui/editing/TextSession.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

std::uint64_t TextSession::lastRevision = 0;

// A field still published when the UI ends, such as when the app restarts while it edits, stops editing with it.
TextSession::~TextSession() {
    if (published) {
        input.finish();
    }
}

bool TextSession::limit(ImGuiInputTextCallbackData& data, int maxLength) {
    if (maxLength <= 0) {
        return false;
    }

    const std::string_view buffer(data.Buf, static_cast<std::size_t>(data.BufTextLen));
    const std::size_t end = core::Utf8::getOffset(buffer, static_cast<std::size_t>(maxLength));
    if (end >= buffer.size()) {
        return false;
    }

    data.DeleteChars(static_cast<int>(end), data.BufTextLen - static_cast<int>(end));
    return true;
}

void TextSession::apply(ImGuiInputTextCallbackData& data, const platform::TextInput::Edit& edit) {
    if (std::string_view(data.Buf, static_cast<std::size_t>(data.BufTextLen)) != edit.text) {
        data.DeleteChars(0, data.BufTextLen);

        if (!edit.text.empty()) {
            data.InsertChars(0, edit.text.data(), edit.text.data() + edit.text.size());
        }
    }

    const std::string_view buffer(data.Buf, static_cast<std::size_t>(data.BufTextLen));
    data.SelectionStart = static_cast<int>(core::Utf8::getOffset(buffer, static_cast<std::size_t>(std::max(0, edit.selectionStart))));
    data.SelectionEnd = static_cast<int>(core::Utf8::getOffset(buffer, static_cast<std::size_t>(std::max(0, edit.selectionEnd))));
    data.CursorPos = data.SelectionEnd;
}

std::pair<int, int> TextSession::getSelection(const ImGuiInputTextCallbackData& data) {
    const std::string_view buffer(data.Buf, static_cast<std::size_t>(data.BufTextLen));

    // clang-format off
    const auto toIndex = [buffer](int offset) {
        const auto clamped = static_cast<std::size_t>(std::clamp(offset, 0, static_cast<int>(buffer.size())));
        return static_cast<int>(core::Utf8::countCodePoints(buffer.substr(0, clamped)));
    };
    // clang-format on

    if (data.SelectionStart == data.SelectionEnd) {
        const int caret = toIndex(data.CursorPos);
        return {caret, caret};
    }

    return {toIndex(std::min(data.SelectionStart, data.SelectionEnd)), toIndex(std::max(data.SelectionStart, data.SelectionEnd))};
}

void TextSession::receiveEdit(platform::TextInput::Edit edit) {
    if (active != 0 && edit.field == active) {
        pending = std::move(edit);
    }
}

// The field being edited takes the value with the caret after it, against the revision it has, so the value replaces its text as an edit of the native field would.
void TextSession::receiveAutofill(platform::TextInput::Edit edit) {
    if (edit.field == 0) {
        return;
    }

    if (edit.field == active) {
        const auto end = static_cast<int>(core::Utf8::countCodePoints(edit.text));
        pending = platform::TextInput::Edit{.field = active, .revision = revision, .text = std::move(edit.text), .selectionStart = end, .selectionEnd = end};
        return;
    }

    const auto filled = std::ranges::find(autofills, edit.field, &platform::TextInput::Edit::field);
    if (filled != autofills.end()) {
        filled->text = std::move(edit.text);
        return;
    }

    autofills.push_back(std::move(edit));
}

bool TextSession::takeAutofill(ImGuiID id, std::string& value) {
    const auto filled = std::ranges::find(autofills, std::uint64_t{id}, &platform::TextInput::Edit::field);
    if (filled == autofills.end()) {
        return false;
    }

    value = std::move(filled->text);
    autofills.erase(filled);
    return true;
}

void TextSession::beginFrame(const graphics::Viewport& frameViewport, float uiScale, float dragSlop, float deltaSeconds, bool pointerDown) {
    viewport = frameViewport;
    slop = dragSlop;
    origin = frameViewport.getVisibleRect().getMin();
    scale = uiScale;
    fields.clear();
    submittedForm = 0;
    activeThisFrame = false;
    focusRequested = false;

    // A keyboard that moved while the UI held its place under a press is already where it stops once the press lifts, so the UI glides there instead of jumping.
    if (pointerDown) {
        keyboardMoved = false;
        return;
    }

    // The field was drawn moved up by the lift of its GUI in the last frame, so its place without the lift decides how far the UI must move, and the field never leaves the top of the screen.
    float target = 0.0F;
    if (active != 0 && !keyboard.isEmpty()) {
        const float top = bounds.getTop() + fieldLift;
        const float overlap = bounds.getBottom() + fieldLift + kKeyboardMargin - keyboard.getTop();
        target = std::clamp(overlap, 0.0F, std::max(0.0F, top - kKeyboardMargin));
    }

    keyboardTarget = target;
    keyboardLift += (target - keyboardLift) * std::min(1.0F, deltaSeconds * kKeyboardSpeed);
    if (keyboardMoved || std::abs(target - keyboardLift) < 0.5F) {
        keyboardLift = target;
    }

    keyboardMoved = false;

    // The lift moves what the GUIs draw and never their layout, so the field moves by exactly the offset and its place without the offset stays the same whatever the offset is. It moves by whole pixels of the screen, so every edge stays on the pixel where the layout put it.
    keyboardOffset = LayoutContext::roundTo(keyboardLift, frameViewport.getPixelsPerUnit().y * uiScale);
}

void TextSession::addField(ImGuiID id, const math::Rect& fieldBounds, float lift, const platform::TextInput::Options& fieldOptions) {
    fields.push_back({.id = id, .bounds = fieldBounds, .lift = lift, .options = fieldOptions, .form = currentForm});

    // The texts outlive the frame in the place of their field, so a field whose text did not grow reuses the storage of the frames before.
    if (fieldTexts.size() < fields.size()) {
        fieldTexts.emplace_back();
    }
}

void TextSession::placeHandles(ImGuiID id, const TextHandles::Field& field, const TextEditor::Look& look) {
    if (id != active) {
        return;
    }

    handles.place(field);
    handleLook = &look;
}

void TextSession::setFieldText(ImGuiID id, std::string_view value) {
    const auto entry = std::ranges::find(fields, id, &Entry::id);
    if (entry == fields.end()) {
        return;
    }

    const auto index = static_cast<std::size_t>(entry - fields.begin());
    fieldTexts[index].assign(value);
}

void TextSession::submit(ImGuiID id) {
    const auto entry = std::ranges::find(fields, id, &Entry::id);
    if (entry == fields.end() || entry->form == 0) {
        return;
    }

    submittedForm = entry->form;
}

void TextSession::synchronize(ImGuiInputTextCallbackData& data) {
    const auto entry = std::ranges::find(fields, data.ID, &Entry::id);
    if (entry == fields.end()) {
        return;
    }

    const bool activated = data.EventActivated || data.ID != active;
    if (activated) {
        active = data.ID;
        revision = ++lastRevision;
        pressed = false;
        pending.reset();
        action.reset();
        command.reset();
        pasted.reset();
        hideEditMenus();
        compositionStart = -1;
        compositionEnd = -1;
        caretRect = entry->bounds;
        original.assign(data.Buf, static_cast<std::size_t>(data.BufTextLen));
    }

    options = entry->options;
    form = entry->form;
    bounds = entry->bounds;
    fieldLift = entry->lift;
    activeThisFrame = true;

    // An edit made against an older revision, or in a frame where ImGui itself changed the text, answers a text the field no longer shows.
    const bool edited = data.EventFlag == ImGuiInputTextFlags_CallbackEdit;
    bool applied = false;
    if (pending) {
        if (!activated && !edited && pending->revision == revision) {
            apply(data, *pending);
            compositionStart = pending->compositionStart;
            compositionEnd = pending->compositionEnd;
            applied = true;
        }

        pending.reset();
    }

    // Cancelling brings back the text the field had when it took the focus, before its editor lets it go.
    if (action == platform::TextInput::Action::Cancel) {
        const auto end = static_cast<int>(core::Utf8::countCodePoints(original));
        apply(data, {.text = original, .selectionStart = end, .selectionEnd = end});
        applied = true;
    }

    if (!activated) {
        runCommand(data);
    }

    // The UI changed the field when ImGui edited it, when the limit cut it, or when the caret moved without an edit of the platform, as a click in the field moves it.
    const bool cut = limit(data, options.maxLength);
    const std::string_view current(data.Buf, static_cast<std::size_t>(data.BufTextLen));
    const auto [start, end] = getSelection(data);
    const bool changed = edited || cut || std::exchange(pressed, false) || (!applied && (current != text || start != selectionStart || end != selectionEnd));
    if (changed && !activated) {
        revision = ++lastRevision;
        compositionStart = -1;
        compositionEnd = -1;
        hideEditMenus();
    }

    text.assign(current);
    selectionStart = start;
    selectionEnd = end;
}

void TextSession::receivePaste(std::uint64_t field, std::string value) {
    if (field != active) {
        return;
    }

    if (options.keyboard != platform::TextInput::Keyboard::Multiline) {
        std::erase_if(value, [](char character) { return character == '\n' || character == '\r'; });
    }

    pasted = std::move(value);
}

// A secret field never hands its text to the clipboard, so its cut and copy do nothing, as its edit menu never offers them.
void TextSession::runCommand(ImGuiInputTextCallbackData& data) {
    if (pasted) {
        replaceSelection(data, *pasted);
        pasted.reset();
    }

    if (!command) {
        return;
    }

    const platform::TextInput::EditCommand picked = *std::exchange(command, std::nullopt);
    if (picked == platform::TextInput::EditCommand::SelectAll) {
        data.SelectAll();
        data.CursorPos = data.BufTextLen;
        return;
    }

    const int first = std::min(data.SelectionStart, data.SelectionEnd);
    const int last = std::max(data.SelectionStart, data.SelectionEnd);
    const bool secret = options.keyboard == platform::TextInput::Keyboard::Password;
    if (secret || first == last || picked == platform::TextInput::EditCommand::Paste) {
        return;
    }

    copied.assign(data.Buf + first, static_cast<std::size_t>(last - first));
    ImGui::SetClipboardText(copied.c_str());
    if (picked == platform::TextInput::EditCommand::Cut) {
        data.DeleteChars(first, last - first);
        data.SelectionStart = first;
        data.SelectionEnd = first;
        data.CursorPos = first;
    }
}

void TextSession::replaceSelection(ImGuiInputTextCallbackData& data, std::string_view value) {
    const int first = data.HasSelection() ? std::min(data.SelectionStart, data.SelectionEnd) : data.CursorPos;
    const int last = data.HasSelection() ? std::max(data.SelectionStart, data.SelectionEnd) : data.CursorPos;
    data.DeleteChars(first, last - first);
    if (!value.empty()) {
        data.InsertChars(first, value.data(), value.data() + value.size());
    }

    const int caret = first + static_cast<int>(value.size());
    data.SelectionStart = caret;
    data.SelectionEnd = caret;
    data.CursorPos = caret;
}

// The fields of a form follow each other in the order they drew, and so do the fields outside every form.
bool TextSession::focusNextField() {
    const auto current = std::ranges::find(fields, active, &Entry::id);
    if (current == fields.end()) {
        return false;
    }

    const auto next = std::find_if(current + 1, fields.end(), [this](const Entry& entry) { return entry.form == form; });
    if (next == fields.end()) {
        return false;
    }

    focusTarget = next->id;
    return true;
}

bool TextSession::takeFocus(ImGuiID id) noexcept {
    if (id == 0 || id != focusTarget) {
        return false;
    }

    focusTarget = 0;
    return true;
}

void TextSession::placeEditMenu(const math::Rect& selection) noexcept {
    if (menuRequest) {
        menuRequest->target = menuRequest->point ? math::Rect{menuRequest->point->x, menuRequest->point->y, 0.0F, 0.0F} : selection;
    }
}

// The menu offers what the field can do with its selection: cut and copy while it selects text that is no secret, paste always, and select all while some of the text is not selected. The menu of the system takes the field as the platform has it, so it shows once the field was published with its selection, and a system without a menu for the field leaves it to the UI.
void TextSession::showEditMenu() {
    const MenuRequest request = *std::exchange(menuRequest, std::nullopt);
    if (!request.target) {
        return;
    }

    std::vector<platform::TextInput::EditCommand> commands;
    const bool secret = options.keyboard == platform::TextInput::Keyboard::Password;
    if (!secret && selectionStart != selectionEnd) {
        commands.push_back(platform::TextInput::EditCommand::Cut);
        commands.push_back(platform::TextInput::EditCommand::Copy);
    }

    commands.push_back(platform::TextInput::EditCommand::Paste);
    const auto length = static_cast<int>(core::Utf8::countCodePoints(text));
    if (length > 0 && (selectionStart > 0 || selectionEnd < length)) {
        commands.push_back(platform::TextInput::EditCommand::SelectAll);
    }

    try {
        input.showEditMenu(active, toFramebuffer(*request.target), commands);
        systemMenuShown = true;
        editMenu.reset();
    } catch (const core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_UNSUPPORTED) {
            throw;
        }

        editMenu = EditMenu{.field = active, .target = *request.target, .atPoint = request.point.has_value(), .commands = std::move(commands)};
    }
}

void TextSession::hideEditMenus() {
    if (std::exchange(systemMenuShown, false)) {
        input.hideEditMenu();
    }

    closeEditMenu();
}

std::optional<platform::TextInput::Action> TextSession::takeAction(ImGuiID id) {
    if (id != active) {
        return std::nullopt;
    }

    return std::exchange(action, std::nullopt);
}

std::optional<std::pair<int, int>> TextSession::getComposition(ImGuiID id) const {
    if (id != active || compositionStart < 0 || compositionEnd <= compositionStart) {
        return std::nullopt;
    }

    return std::pair{compositionStart, compositionEnd};
}

// Without a field that edits, the other ImGui inputs, such as those of `haylen.imgui`, type through the plain keyboard, which holds the native input like a field.
void TextSession::publish(bool plainKeyboard) {
    const bool composing = compositionStart >= 0 && compositionEnd > compositionStart;
    if (!activeThisFrame) {
        active = 0;
        pending.reset();
        action.reset();
        command.reset();
        pasted.reset();
        menuRequest.reset();
        hideEditMenus();
        compositionStart = -1;
        compositionEnd = -1;

        // A tapped field that waits for the focus takes over the native input from the field that edited, so the platform keeps editing meanwhile and never closes its keyboard in between.
        const bool keyboardPublished = published && published->id == platform::TextInput::kKeyboardField;
        if (plainKeyboard && !keyboardPublished) {
            published = platform::TextInput::getKeyboardField();
            input.edit(*published);
        } else if (!plainKeyboard && published && !focusRequested) {
            published.reset();
            input.finish();
        }
    } else if (!composing && !isOpenedByAHeldPress()) {
        // The field compares with the one the platform has in place, so a field that did not change costs no copy of its text.
        const math::Rect fieldBounds = toFramebuffer(bounds);
        const math::Rect caret = toFramebuffer(caretRect);
        const bool sameText = published && published->id == active && published->revision == revision && published->text == text && published->selectionStart == selectionStart && published->selectionEnd == selectionEnd;
        const bool same = sameText && published->bounds == fieldBounds && published->caret == caret && published->options == options && published->form == form;
        if (!same) {
            platform::TextInput::Field field{.id = active, .revision = revision, .text = text, .selectionStart = selectionStart, .selectionEnd = selectionEnd, .bounds = fieldBounds, .caret = caret, .options = options, .form = form};
            input.edit(field);
            published = std::move(field);
        }

        if (menuRequest) {
            showEditMenu();
        }
    }

    publishVisibleFields();
    if (submittedForm != 0) {
        input.submitForm(submittedForm);
    }

    // A value for a field that did not draw since the system filled it answers a field that is gone, as does a focus for a field that did not draw, and the handles go with a field that stopped editing or drawing.
    autofills.clear();
    focusTarget = 0;
    if (handleLook == nullptr) {
        handles.hide();
    }

    handleLook = nullptr;
}

// A field that the accept of a keyboard, a gamepad or a remote opens reaches the platform once the press ends, as native controls act on the release, so the release never types into the keyboard of the system, such as the key under the focus of the keyboard of the Apple TV.
bool TextSession::isOpenedByAHeldPress() const {
    const bool opening = !published || published->id != active;
    return opening && std::ranges::any_of(kAcceptKeys, [](ImGuiKey key) { return ImGui::IsKeyDown(key); });
}

math::Rect TextSession::toFramebuffer(const math::Rect& rect) const noexcept {
    return math::Rect::fromMinMax(viewport.toFramebuffer(rect.getMin() * scale + origin), viewport.toFramebuffer(rect.getMax() * scale + origin));
}

// The list is rebuilt every frame in storage kept from the frames before, with the text that each field holds, and the platform hears it only when it or the slop of a tap changes. A press that travels the slop of a drag scrolls instead of tapping.
void TextSession::publishVisibleFields() {
    visibleFields.resize(fields.size());
    for (std::size_t index = 0; index < fields.size(); ++index) {
        const Entry& entry = fields[index];
        platform::TextInput::Field& field = visibleFields[index];
        field.id = entry.id;
        field.text.assign(fieldTexts[index]);
        field.bounds = toFramebuffer(entry.bounds);
        field.options = entry.options;
        field.form = entry.form;
    }

    const float tapSlop = toFramebuffer({0.0F, 0.0F, slop, 0.0F}).width;
    if (visibleFields != sentFields || tapSlop != sentTapSlop) {
        input.setVisibleFields(visibleFields, tapSlop);
        sentFields = visibleFields;
        sentTapSlop = tapSlop;
    }
}

} // namespace haylen::ui
