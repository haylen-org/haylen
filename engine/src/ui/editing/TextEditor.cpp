#include "ui/editing/TextEditor.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

#include "haylen/core/Utf8.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

std::string_view TextEditor::writeBullets(std::string_view value, std::string& bullets) {
    bullets.clear();
    for (std::size_t index = core::Utf8::countCodePoints(value); index > 0; --index) {
        bullets += kBullet;
    }

    return bullets;
}

TextFieldLayout TextEditor::layOut(Context& context, std::string_view shown, const text::Style& style) {
    return {Typography::layout(context, Theme::Font::Body, shown, style), context.getFrameCodePoints(shown)};
}

math::Vec2 TextEditor::getOrigin(const text::Layout& laid, const math::Rect& area, math::Vec2 scroll, bool rightToLeft, bool multiline, bool centered) {
    const math::Vec2 size = laid.size;
    float x = rightToLeft ? area.getRight() - size.x : area.x;
    if (isCentered(size, area, multiline, centered)) {
        x = area.x + (area.width - size.x) * 0.5F;
    }

    return {x + scroll.x, getTop(size.y, area, multiline) - scroll.y};
}

float TextEditor::getTop(float height, const math::Rect& area, bool multiline) noexcept {
    return multiline ? area.y : area.y + (area.height - height) * 0.5F;
}

bool TextEditor::isCentered(math::Vec2 size, const math::Rect& area, bool multiline, bool centered) noexcept {
    return centered && !multiline && size.x + kCaretMargin * 2.0F <= area.width;
}

std::size_t TextEditor::toPosition(std::string_view text, int bytes) {
    const auto clamped = static_cast<std::size_t>(std::clamp(bytes, 0, static_cast<int>(text.size())));
    return core::Utf8::countCodePoints(text.substr(0, clamped));
}

// The lines of an editor of many lines wrap at the width of its area, so its text only scrolls down and keeps the caret above the part `cover` of the area that the on-screen keyboard covers, while a field of one line scrolls to the left for left-to-right text and to the right for right-to-left text, and never further than its overflow.
void TextEditor::follow(math::Vec2& scroll, const TextFieldLayout& field, const math::Rect& caret, const math::Rect& area, float cover, bool rightToLeft, bool multiline) {
    const math::Vec2 size = field.getLayout().size;
    if (multiline) {
        const float shownBottom = area.getBottom() - cover;
        if (caret.y < area.y) {
            scroll.y -= area.y - caret.y;
        } else if (caret.getBottom() > shownBottom) {
            scroll.y += caret.getBottom() - shownBottom;
        }

        scroll = {0.0F, std::clamp(scroll.y, 0.0F, std::max(0.0F, size.y + cover - area.height))};
        return;
    }

    if (caret.x > area.getRight() - kCaretMargin) {
        scroll.x -= caret.x - (area.getRight() - kCaretMargin);
    } else if (caret.x < area.x + kCaretMargin) {
        scroll.x += area.x + kCaretMargin - caret.x;
    }

    const float overflow = std::max(0.0F, size.x + kCaretMargin * 2.0F - area.width);
    scroll.x = rightToLeft ? std::clamp(scroll.x, 0.0F, overflow) : std::clamp(scroll.x, -overflow, 0.0F);
}

int TextEditor::callback(ImGuiInputTextCallbackData* data) {
    const Editing& editing = *static_cast<const Editing*>(data->UserData);
    if (data->EventFlag != ImGuiInputTextFlags_CallbackEdit) {
        placeCaret(*data, editing);
    }

    editing.session->synchronize(*data);
    return 0;
}

// ImGui places the caret by its own glyphs, which know no shaping or direction, so the caret moves again here by the shaped text: a press, or the tap of a finger that began the editing, puts it at the character under the pointer, a second press or a finger held still selects the word there, a drag of the mouse selects up to the pointer, a handle moves the end it holds, and the arrow keys move it one character on screen. Word jumps with a modifier key keep the reading order of ImGui. A finger shows the handles of touch editing, and the mouse and the keys hide them.
void TextEditor::placeCaret(ImGuiInputTextCallbackData& data, const Editing& editing) {
    const ImGuiIO& io = ImGui::GetIO();
    const PointerFrame& frame = editing.context->getBackend().getPointer();
    const PointerFrame::Button& press = frame.getButton();
    const std::optional<math::Vec2> pointer = frame.getPosition();
    const math::Vec2 point = editing.tap.value_or(frame.getLastPosition());
    const bool pressed = editing.tap.has_value() || (press.began && pointer && editing.bounds.contains(*pointer));
    const bool dragged = !frame.isTouch() && frame.isDragging(input::MouseButton::Left, io.MouseDragThreshold) && editing.bounds.contains(press.start) && press.series == 1;
    const bool arrows = editing.cursor >= 0 && !io.KeyCtrl && !io.KeyAlt && !io.KeySuper;
    const bool left = arrows && ImGui::IsKeyPressed(ImGuiKey_LeftArrow);
    const bool right = arrows && ImGui::IsKeyPressed(ImGuiKey_RightArrow);
    const bool up = arrows && editing.multiline && ImGui::IsKeyPressed(ImGuiKey_UpArrow);
    const bool down = arrows && editing.multiline && ImGui::IsKeyPressed(ImGuiKey_DownArrow);
    if (!pressed && !dragged && !editing.handle && !editing.menuPoint && left == right && up == down) {
        return;
    }

    // Only a press, a drag or an arrow key lays the text out, so a focused field that nobody touches costs nothing.
    const std::string_view buffer(data.Buf, static_cast<std::size_t>(data.BufTextLen));
    std::string bullets;
    const TextFieldLayout field = layOut(*editing.context, editing.password ? writeBullets(buffer, bullets) : buffer, editing.style);
    const math::Vec2 origin = getOrigin(field.getLayout(), editing.area, editing.scroll, editing.rightToLeft, editing.multiline, editing.centered);
    // clang-format off
    const auto toBytes = [buffer](std::size_t position) {
        return static_cast<int>(core::Utf8::getOffset(buffer, position));
    };
    const auto select = [&data](int anchor, int caret) {
        data.SelectionStart = anchor;
        data.SelectionEnd = caret;
        data.CursorPos = caret;
    };
    // clang-format on

    TextHandles& handles = editing.session->getHandles();
    if (editing.menuPoint) {
        handles.hide();
        editing.session->notePress();
        const int caret = toBytes(field.hitTest(*editing.menuPoint - origin));
        const int first = std::min(data.SelectionStart, data.SelectionEnd);
        const int last = std::max(data.SelectionStart, data.SelectionEnd);
        if (editing.menuStartsEditing || first == last || caret < first || caret > last) {
            select(caret, caret);
        }

        editing.session->requestEditMenu(*editing.menuPoint);
        return;
    }

    if (editing.handle) {
        const int caret = toBytes(field.hitTest(editing.handle->point - origin));
        const bool start = editing.handle->handle == TextHandles::Handle::Start;
        const int stays = start ? std::max(data.SelectionStart, data.SelectionEnd) : std::min(data.SelectionStart, data.SelectionEnd);
        const bool moving = editing.handle->handle != TextHandles::Handle::Caret;
        select(moving ? (editing.handle->first ? stays : data.SelectionStart) : caret, caret);
        return;
    }

    if (pressed) {
        editing.session->notePress();
        const bool finger = editing.tap.has_value() || frame.isTouch();
        if (finger) {
            handles.show();
        } else {
            handles.hide();
        }

        const int caret = toBytes(field.hitTest(point - origin));
        if (editing.tapWord || (!editing.tap && press.clicks == 2)) {
            const auto [begin, end] = field.getWord(toPosition(buffer, caret));
            select(toBytes(begin), toBytes(end));
            if (editing.tapWord) {
                editing.session->requestEditMenu(std::nullopt);
            }

            return;
        }

        select(io.KeyShift && editing.anchor >= 0 ? editing.anchor : caret, caret);
        return;
    }

    handles.hide();
    if (dragged) {
        select(data.SelectionStart, toBytes(field.hitTest(frame.getLastPosition() - origin)));
        return;
    }

    const std::size_t from = toPosition(buffer, editing.cursor);
    const int caret = toBytes(left != right ? field.moveAcross(from, right) : field.moveAlong(from, down));
    select(io.KeyShift ? editing.anchor : caret, caret);
}

std::optional<TextEditor::EditingPress> TextEditor::findEditingPress(const Context& context, ImGuiID id) {
    const Component* node = context.getDrawingNode();
    const std::optional<PointerState::Press>* press = node != nullptr ? &node->getPointerState().getPress() : nullptr;
    if (press == nullptr || !*press || (*press)->part != id || (*press)->button != input::MouseButton::Left) {
        return std::nullopt;
    }

    const PointerState::Press& found = **press;
    const bool touch = found.device == PointerEvent::Device::Touch;
    const bool word = touch && found.isHeld() && found.won == GestureArena::Gesture::LongPress;
    const bool starts = touch ? (found.tapped && found.over == id) || word : found.began;
    if (!starts) {
        return std::nullopt;
    }

    return EditingPress{.position = found.position, .word = word, .startTime = found.startTime};
}

// The bar keeps inside the frame of the field, and the text and the ImGui field leave its lane.
TextEditor::Geometry TextEditor::place(Context& context, const math::Rect& bounds, Theme::Surface surface, const Options& options, bool multiline, bool barShown) {
    Geometry geometry;
    geometry.frame = Surfaces::getFrame(context, surface);
    geometry.barArea = bounds.inset(geometry.frame);

    const math::Rect padded = bounds.inset(options.padding).inset(Surfaces::getPadding(context, surface));
    const float wholeStart = padded.x + options.reserveStart;
    const math::Rect reserved = math::Rect::fromMinMax({wholeStart, padded.y}, {std::max(wholeStart, padded.getRight() - options.reserveEnd), padded.getBottom()});
    const math::Rect whole = context.mirror(reserved, padded);
    geometry.inner = barShown ? Scrollbar::getContentBox(context, geometry.barArea, whole, false) : whole;

    // An editor of many lines keeps the padding of a control above its first line, and a field of one line centers its line.
    geometry.paddingX = context.getMetric(Theme::Metric::ControlPaddingX) * 0.5F;
    geometry.fontSize = context.getFontHeight(Theme::Font::Body);
    geometry.paddingY = multiline ? context.getMetric(Theme::Metric::ControlPaddingY) : std::max(0.0F, (geometry.inner.height - geometry.fontSize) * 0.5F);
    const float spacingY = multiline ? geometry.paddingY : 0.0F;
    const math::Rect spaced = whole.inset({geometry.paddingX, spacingY, geometry.paddingX, spacingY});
    geometry.area = barShown ? Scrollbar::getContentBox(context, geometry.barArea, spaced, false) : spaced;
    return geometry;
}

// Text being typed fills its lines as far as they go, so the lines before the caret keep their words as it moves on.
text::Style TextEditor::getTextStyle(Context& context, const Geometry& geometry, bool multiline) {
    text::Style style = Typography::getStyle(context, Theme::Font::Body, multiline ? std::max(1.0F, geometry.area.width) : -1.0F);
    style.balance = text::Balance::None;
    return style;
}

// ImGui edits the text while the field draws it, so everything ImGui would draw of it is transparent. The field presses through its node: a mouse starts the editing where it went down, and a finger only once it taps the field, as on a phone, so a drag that starts on the field scrolls the area around it, while a press anywhere else ends the editing.
TextEditor::Input TextEditor::edit(Context& context, std::string& value, const Options& options, const Geometry& geometry, Editing& editing, ImGuiID id, bool focused) {
    const ImVec4 hidden(0.0F, 0.0F, 0.0F, 0.0F);
    ImGui::SetCursorScreenPos(ImGuiConverter::toImVec2(geometry.inner.getMin()));
    ImGui::PushFont(context.getFont(Theme::Font::Body), geometry.fontSize);

    for (const ImGuiCol color : {ImGuiCol_FrameBg, ImGuiCol_Text, ImGuiCol_TextDisabled, ImGuiCol_TextSelectedBg, ImGuiCol_InputTextCursor, ImGuiCol_NavCursor}) {
        ImGui::PushStyleColor(color, hidden);
    }

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {geometry.paddingX, geometry.paddingY});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 0.0F);

    ImGuiStorage& storage = *ImGui::GetStateStorage();
    const ImGuiID tapped = ImGui::GetID("##tapped");
    const ImGuiID tapX = ImGui::GetID("##tapX");
    const ImGuiID tapY = ImGui::GetID("##tapY");
    const ImGuiID tapWord = ImGui::GetID("##tapWord");
    const ImGuiID tapMenu = ImGui::GetID("##tapMenu");
    if (const std::optional<EditingPress> place = focused ? std::nullopt : findEditingPress(context, id)) {
        storage.SetBool(tapped, true);
        storage.SetFloat(tapX, place->position.x);
        storage.SetFloat(tapY, place->position.y);
        storage.SetBool(tapWord, place->word);
        storage.SetBool(tapMenu, false);
    }

    const Component* node = context.getDrawingNode();
    const bool hovered = node != nullptr && node->getPointerState().getHoveredPart() == id;
    if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
    }

    // A right click opens the edit menu of the field, and starts the editing of a field that does not edit yet.
    const PointerFrame& pointer = context.getBackend().getPointer();
    const std::optional<math::Vec2> position = pointer.getPosition();
    if (hovered && position && pointer.hasBegun(input::MouseButton::Right) && editing.bounds.contains(*position)) {
        if (focused) {
            editing.menuPoint = *position;
        } else {
            storage.SetBool(tapped, true);
            storage.SetFloat(tapX, position->x);
            storage.SetFloat(tapY, position->y);
            storage.SetBool(tapWord, false);
            storage.SetBool(tapMenu, true);
        }
    }

    // A press outside the field and a focus that moves to another target, such as with Tab, end the editing.
    const std::optional<math::Vec2> began = pointer.hasAnyBegun() ? position : std::nullopt;
    const ImGuiID target = context.getFocus().getFocusedTarget();
    const bool pressedOutside = began && !editing.bounds.contains(*began) && !editing.session->isOnEditingControl(*began);
    if (focused && (pressedOutside || (target != 0 && target != id))) {
        ImGui::ClearActiveID();
    }

    // The focus reaches the field a frame or two after it is asked for, so the tap waits until the field edits and places the caret, or opens the menu of a right click, in the frame the editing starts. The field that a return key labelled `next` moves to takes the focus without closing the native input of the field before it.
    if (storage.GetBool(tapped) && focused) {
        storage.SetBool(tapped, false);
    } else if (storage.GetBool(tapped)) {
        const math::Vec2 tap{storage.GetFloat(tapX), storage.GetFloat(tapY)};
        if (storage.GetBool(tapMenu)) {
            editing.menuPoint = tap;
            editing.menuStartsEditing = true;
        } else {
            editing.tap = tap;
            editing.tapWord = storage.GetBool(tapWord);
        }

        editing.session->noteFocusRequest();
        ImGui::SetKeyboardFocusHere();
    } else if (editing.session->takeFocus(id)) {
        editing.session->noteFocusRequest();
        ImGui::SetKeyboardFocusHere();
    } else if (options.focus) {
        ImGui::SetKeyboardFocusHere();
    }

    ImGuiInputTextFlags flags = ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_CallbackEdit;
    if (editing.password) {
        flags |= ImGuiInputTextFlags_Password;
    }

    Input input;
    if (editing.multiline) {
        static_cast<void>(ImGui::InputTextMultiline("##field", &value, ImGuiConverter::toImVec2(geometry.inner.getSize()), flags, &callback, &editing));
    } else {
        ImGui::SetNextItemWidth(geometry.inner.width);
        input.submitted = ImGui::InputText("##field", &value, flags | ImGuiInputTextFlags_EnterReturnsTrue, &callback, &editing);
    }

    input.edited = ImGui::IsItemEdited();

    // ImGui ends the editing of the field on the escape key and on the cancel of a gamepad, which it hears while the field edits.
    const bool cancelKey = ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
    input.cancelled = focused && ImGui::GetActiveID() != id && !input.submitted && cancelKey;

    // A submit, cancel or dismiss of the platform ends the editing of the field, and only a submit reports the text. The native field reports it after the person may have pressed another item already, such as the dismiss that a tap on the next field makes, so the action ends the editing only while the field still edits and never takes the press of that item.
    if (const std::optional<platform::TextInput::Action> action = editing.session->takeAction(id)) {
        input.submitted = input.submitted || action == platform::TextInput::Action::Submit;
        input.cancelled = input.cancelled || action == platform::TextInput::Action::Cancel;
        if (ImGui::GetActiveID() == id) {
            ImGui::ClearActiveID();
        }
    }

    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(6);
    ImGui::PopFont();
    return input;
}

// The wheel and a finger scroll the lines of an editor of many lines, the scroll then keeps the caret of a focused field in view, and the scroll bar moves the lines last. A field of one line that is not focused shows the start of its text.
math::Vec2 TextEditor::scrollText(const Editing& editing, const Options& options, const Geometry& geometry, const TextFieldLayout* field, std::optional<std::size_t> caret, ImGuiID id, float overflow, bool barShown) {
    Context& context = *editing.context;
    math::Vec2 scroll = editing.scroll;

    // The lines that the on-screen keyboard covers scroll above it, as the content of every area that scrolls does.
    const float cover = editing.multiline ? context.getBackend().getKeyboardCover(geometry.area) : 0.0F;
    const float reach = overflow + cover;
    if (editing.multiline) {
        const bool hovered = context.getBackend().isPointerIn(editing.bounds);
        scroll.y = static_cast<float>(options.scrolling->lines.update(context, id, editing.bounds, reach, geometry.area.height, hovered, options.scrolling->physics));
    }

    const float wheeled = scroll.y;
    if (field != nullptr && caret) {
        const math::Vec2 origin = getOrigin(field->getLayout(), geometry.area, scroll, editing.rightToLeft, editing.multiline, editing.centered);
        const math::Rect shownCaret = field->getCaret(*caret).translated(origin);
        follow(scroll, *field, shownCaret, geometry.area, cover, editing.rightToLeft, editing.multiline);
    } else if (!editing.multiline) {
        scroll = {};
    }

    if (barShown) {
        const float radius = Surfaces::getInnerRadius(context.getMetric(Theme::Metric::ControlRadius), editing.rightToLeft ? geometry.frame.left : geometry.frame.right);
        if (const std::optional<double> offset = options.scrolling->bar.interact(context, geometry.barArea, false, false, scroll.y, reach, geometry.area.height, radius)) {
            scroll.y = static_cast<float>(*offset);
        }
    }

    // The caret and the bar move the lines at once.
    if (editing.multiline && scroll.y != wheeled) {
        options.scrolling->lines.jumpTo(scroll.y);
    }

    return scroll;
}

// An empty field shows its placeholder where its text would start, which reads from the edge it returns.
TextEditor::Placed TextEditor::placeValue(const Editing& editing, std::string_view shown, std::string_view placeholder, math::Vec2 origin, math::Vec2 offset, Look& look, bool& changed) {
    Context& context = *editing.context;
    Placed placed{.origin = origin};
    const bool empty = shown.empty();
    std::string_view text = shown;
    if (empty) {
        text::Style ink = editing.style;
        ink.color = context.getColor(Theme::Color::TextMuted);
        const std::shared_ptr<const text::Layout> laid = Typography::layout(context, Theme::Font::Body, placeholder, ink);
        const math::Vec2 placeholderOrigin = getOrigin(*laid, editing.area, {}, editing.rightToLeft, editing.multiline, editing.centered);
        placed.origin = {std::floor(placeholderOrigin.x), placeholderOrigin.y};
        text = placeholder;
        if (!placeholder.empty()) {
            placed.placeholderEdge = editing.rightToLeft ? placed.origin.x + laid->size.x : placed.origin.x;
        }
    }

    const math::Vec2 recorded = placed.origin - offset;
    if (look.text != text || look.placeholder != empty || look.origin != recorded) {
        look.text.assign(text);
        look.placeholder = empty;
        look.origin = recorded;
        changed = true;
    }

    return placed;
}

bool TextEditor::keepSelection(Context& context, std::string_view value, const ImGuiInputTextState* state, const TextFieldLayout* field, math::Vec2 origin, Look& look) {
    std::vector<math::Rect>& boxes = context.getSelectionBoxes();
    boxes.clear();
    if (state != nullptr && field != nullptr && state->HasSelection()) {
        const std::size_t first = toPosition(value, std::min(state->GetSelectionStart(), state->GetSelectionEnd()));
        const std::size_t last = toPosition(value, std::max(state->GetSelectionStart(), state->GetSelectionEnd()));
        field->getSelection(first, last, boxes);
        for (math::Rect& box : boxes) {
            box = box.translated(origin);
        }
    }

    if (boxes == look.selection) {
        return false;
    }

    look.selection.assign(boxes.begin(), boxes.end());
    return true;
}

// The caret blinks like the one of ImGui, and the platform shows its input method at it. The caret of an empty field stands before its placeholder with a caret width of room between them, so it never touches the first letter.
bool TextEditor::keepCaret(const Editing& editing, const ImGuiInputTextState* state, const TextFieldLayout* field, std::optional<std::size_t> position, const Placed& placed, math::Vec2 offset, Look& look) {
    std::optional<math::Rect> shown;
    if (state != nullptr && field != nullptr && position) {
        Context& context = *editing.context;
        const float width = context.getMetric(Theme::Metric::CaretWidth);
        math::Rect caret = field->getCaret(*position).translated(placed.origin);
        if (placed.placeholderEdge) {
            caret.x = *placed.placeholderEdge + (editing.rightToLeft ? width * 1.5F : -width * 1.5F);
        }

        // The blink counts the time of the frames, which keep coming while the caret shows.
        const bool blinking = ImGui::GetIO().ConfigInputTextCursorBlink;
        if (blinking) {
            context.requestFrame();
        }

        const bool lit = !blinking || state->CursorAnim <= 0.0F || std::fmod(state->CursorAnim, 1.20F) <= 0.80F;
        if (lit) {
            shown = math::Rect{caret.x - width * 0.5F, caret.y, width, caret.height}.translated(math::Vec2{} - offset);
        }

        editing.session->setCaret({caret.x, caret.y, 1.0F, caret.height});
    }

    if (shown == look.caret) {
        return false;
    }

    look.caret = shown;
    return true;
}

// The handles follow the ends of the selection, or the caret without one, as the field shows them in UI coordinates, within the area that shows its text.
void TextEditor::placeHandles(const Editing& editing, const ImGuiInputTextState* state, std::string_view value, const TextFieldLayout* field, const Placed& placed, const Geometry& geometry, ImGuiID id, const Look& look) {
    if (state == nullptr || field == nullptr) {
        return;
    }

    const math::Rect caret = editing.session->getCaretRect();
    if (!state->HasSelection()) {
        editing.session->placeHandles(id, {.start = caret, .end = caret, .moving = caret, .clip = geometry.inner}, look);
        return;
    }

    const std::size_t anchor = toPosition(value, state->GetSelectionStart());
    const std::size_t cursor = toPosition(value, state->GetCursorPos());
    const math::Rect start = field->getCaret(std::min(anchor, cursor)).translated(placed.origin);
    const math::Rect end = field->getCaret(std::max(anchor, cursor)).translated(placed.origin);
    const math::Rect moving = field->getCaret(cursor).translated(placed.origin);
    editing.session->placeHandles(id, {.start = start, .end = end, .moving = moving, .clip = geometry.inner}, look);
}

bool TextEditor::isSameFade(const std::optional<graphics2d::Renderer2D::Fade>& first, const std::optional<graphics2d::Renderer2D::Fade>& second) noexcept {
    if (!first || !second) {
        return first.has_value() == second.has_value();
    }

    return first->length == second->length && first->left == second->left && first->top == second->top && first->right == second->right && first->bottom == second->bottom;
}

TextEditor::Result TextEditor::update(Context& context, const math::Rect& bounds, math::Vec2 offset, std::string& value, const Options& options, Look& look) {
    const ImGuiID id = ImGui::GetID("##field");
    const bool focused = ImGui::GetActiveID() == id;
    const bool password = options.input.keyboard == platform::TextInput::Keyboard::Password;
    const bool multiline = options.input.keyboard == platform::TextInput::Keyboard::Multiline;
    TextSession& session = context.getBackend().getTextSession();
    session.addField(id, bounds, context.getKeyboardLift(), options.input);

    // The horizontal scroll of the text lives with the field, and so does whether its text was taller than its area in the last frame, which shows the scroll bar that an editor of many lines asks for from the frame after the text grew, so the area never changes while the text lays out.
    const Theme::Surface surface = focused ? Theme::Surface::FieldFocused : Theme::Surface::Field;
    ImGuiStorage& storage = *ImGui::GetStateStorage();
    const ImGuiID scrollX = ImGui::GetID("##scrollX");
    const ImGuiID overflowed = ImGui::GetID("##overflowed");
    const bool barShown = multiline && options.scrolling->barWanted && storage.GetBool(overflowed);
    const Geometry geometry = place(context, bounds, surface, options, multiline, barShown);
    context.addPointerPart(bounds, id, false);

    const text::Style style = getTextStyle(context, geometry, multiline);

    // The caret and the selection the field had start the frame.
    const float storedLines = multiline ? static_cast<float>(std::max(0.0, options.scrolling->lines.getOffset())) : 0.0F;
    const math::Vec2 storedScroll{storage.GetFloat(scrollX), storedLines};
    Editing editing{.session = &session, .context = &context, .style = style, .bounds = bounds, .area = geometry.area, .scroll = storedScroll, .rightToLeft = context.isRightToLeft(), .password = password, .multiline = multiline, .centered = options.centered};

    // ImGui leaves the start of the last selection behind when the caret moves without selecting, so only a selection anchors a shift press.
    if (const ImGuiInputTextState* stored = ImGui::GetInputTextState(id); focused && stored != nullptr) {
        editing.cursor = stored->GetCursorPos();
        editing.anchor = stored->HasSelection() ? stored->GetSelectionStart() : editing.cursor;
    }

    // A finger held still on the field being edited selects the word under it once, and a handle that a finger drags moves the end it holds.
    if (focused) {
        const ImGuiID wordPress = ImGui::GetID("##wordPress");
        const std::optional<EditingPress> held = findEditingPress(context, id);
        const auto heldSince = held ? static_cast<float>(held->startTime) : 0.0F;
        if (held && held->word && storage.GetFloat(wordPress) != heldSince) {
            storage.SetFloat(wordPress, heldSince);
            editing.tap = held->position;
            editing.tapWord = true;
        }

        editing.handle = session.getHandles().takeTarget();
    }

    const bool filled = !focused && session.takeAutofill(id, value);
    const Input input = edit(context, value, options, geometry, editing, id, focused);
    const bool shortened = limit(value, options.input.maxLength);
    session.setFieldText(id, value);
    if (input.edited) {
        session.getHandles().hide();
    }

    // The field shows its text from the shaped layout, scrolled so the caret stays in view, and a focused field also its selection and caret from the code points of the text.
    const std::string_view shown = password ? writeBullets(value, context.getFrameText()) : std::string_view(value);
    const std::shared_ptr<const text::Layout> laid = Typography::layout(context, Theme::Font::Body, shown, style);
    const ImGuiInputTextState* state = ImGui::GetActiveID() == id ? ImGui::GetInputTextState(id) : nullptr;
    std::optional<TextFieldLayout> field;
    std::optional<std::size_t> caret;
    if (state != nullptr) {
        field.emplace(laid, context.getFrameCodePoints(shown));
        caret = toPosition(value, state->GetCursorPos());
    }

    const float overflow = std::max(0.0F, laid->size.y - geometry.area.height);
    const math::Vec2 scroll = scrollText(editing, options, geometry, field ? &*field : nullptr, caret, id, overflow, barShown);
    storage.SetFloat(scrollX, scroll.x);

    if (multiline) {
        storage.SetBool(overflowed, overflow > 0.0F);
    }

    // Lines that continue past the area fade out along its edges, as the content of the other areas that scroll does.
    const math::Vec2 origin = getOrigin(*laid, geometry.area, scroll, editing.rightToLeft, multiline, options.centered);
    const math::Vec2 back = math::Vec2{} - offset;
    const std::optional<graphics2d::Renderer2D::Fade> fade = multiline ? ScrollFade::getEdges(context, geometry.inner, false, scroll.y, overflow - scroll.y) : std::nullopt;
    const math::Rect painted = bounds.translated(back);
    const math::Rect inner = geometry.inner.translated(back);

    if (input.submitted) {
        session.submit(id);
    }

    Result result{.changed = input.edited || shortened || filled, .submitted = input.submitted, .cancelled = input.cancelled, .item = id};
    if (look.surface != surface || look.focused != focused || look.invalid != options.invalid || look.bounds != painted || look.inner != inner || look.barShown != barShown || !isSameFade(look.fade, fade)) {
        look.surface = surface;
        look.focused = focused;
        look.invalid = options.invalid;
        look.bounds = painted;
        look.inner = inner;
        look.barShown = barShown;
        look.fade = fade;
        result.fieldChanged = true;
    }

    const Scrollbar::Look bar = barShown ? options.scrolling->bar.getLook(offset, 1.0F) : Scrollbar::Look{.alpha = 0.0F};
    if (look.bar != bar) {
        look.bar = bar;
        result.barChanged = true;
    }

    look.style = style;
    look.offset = offset;
    const Placed placed = placeValue(editing, shown, options.placeholder, origin, offset, look, result.fieldChanged);
    const TextFieldLayout* laidField = field ? &*field : nullptr;
    const bool composed = keepComposition(context, session, id, password ? nullptr : laidField, origin - offset, look);
    result.fieldChanged = result.fieldChanged || composed;
    result.selectionChanged = keepSelection(context, value, state, laidField, origin - offset, look);
    result.caretChanged = keepCaret(editing, state, laidField, caret, placed, offset, look);
    placeHandles(editing, state, value, laidField, placed, geometry, id, look);
    if (session.isEditMenuRequested(id)) {
        session.placeEditMenu(getMenuTarget(look, session.getCaretRect()));
    }

    context.getFocus().addTarget(id, bounds);
    Widgets::showFocusRing(context, bounds, id, context.getMetric(Theme::Metric::ControlRadius));
    return result;
}

void TextEditor::paint(Painter& painter, Context& context, const Look& look) {
    paintField(painter, context, look, false);
}

void TextEditor::paintAlone(Painter& painter, Context& context, const Look& look) {
    paintField(painter, context, look, true);
}

// The selection lies under the text and the caret over it, in the layers of the node or, for a field alone, in the same list, and the lines that continue past the area fade out along its edges.
void TextEditor::paintField(Painter& painter, Context& context, const Look& look, bool alone) {
    const Theme::Color border = look.invalid ? Theme::Color::Danger : look.focused ? Theme::Color::Focus : Theme::Color::Border;
    Surfaces::draw(painter, context, look.surface, look.bounds, context.getColor(Theme::Color::Raised), context.getColor(border));
    painter.pushClip(look.inner);
    if (look.fade) {
        painter.pushFade(look.inner, *look.fade);
    }

    if (alone) {
        paintSelection(painter, context, look);
    } else {
        painter.drawLayer(PaintLayer::Selection);
    }

    text::Style ink = look.style;
    const Theme::Color shade = look.placeholder ? Theme::Color::TextMuted : Theme::Color::Text;
    ink.color = context.getColor(look.invalid ? Theme::Color::DangerText : shade);
    Typography::drawLayout(painter, context, Theme::Font::Body, look.text, ink, look.origin);
    if (alone) {
        paintCaret(painter, context, look);
    } else {
        painter.drawLayer(PaintLayer::Caret);
    }

    const math::Color underline = context.getColor(Theme::Color::Text);
    for (const math::Rect& box : look.composition) {
        Widgets::line(painter, {box.x, box.getBottom() - 1.0F}, {box.getRight(), box.getBottom() - 1.0F}, look.compositionWidth, underline);
    }

    if (look.fade) {
        painter.popFade();
    }

    painter.popClip();
}

void TextEditor::paintSelection(Painter& painter, Context& context, const Look& look) {
    const math::Color color = context.getColor(Theme::Color::Selection);
    for (const math::Rect& box : look.selection) {
        Surfaces::fill(painter, box, color, 0.0F);
    }
}

void TextEditor::paintCaret(Painter& painter, Context& context, const Look& look) {
    if (look.caret) {
        Surfaces::fill(painter, *look.caret, context.getColor(Theme::Color::Caret), 0.0F);
    }
}

void TextEditor::paintBar(Painter& painter, Context& context, const Look& look) {
    Scrollbar::paintLook(painter, context, look.bar);
}

// The editor measures a line of its font where `update` places its text in bounds of the size, without a scroll bar and before the text scrolls.
float TextEditor::getBaseline(Context& context, math::Vec2 size, const Options& options) {
    const bool multiline = options.input.keyboard == platform::TextInput::Keyboard::Multiline;
    const Geometry geometry = place(context, {0.0F, 0.0F, size.x, size.y}, Theme::Surface::Field, options, multiline, false);
    const float lineHeight = Typography::getLineHeight(context, Theme::Font::Body);
    return getTop(lineHeight, geometry.area, multiline) + Widgets::getAscent(context, Theme::Font::Body);
}

bool TextEditor::keepComposition(Context& context, const TextSession& session, ImGuiID id, const TextFieldLayout* field, math::Vec2 origin, Look& look) {
    std::vector<math::Rect>& boxes = context.getSelectionBoxes();
    boxes.clear();
    const std::optional<std::pair<int, int>> composition = field != nullptr ? session.getComposition(id) : std::nullopt;
    if (composition) {
        field->getSelection(static_cast<std::size_t>(composition->first), static_cast<std::size_t>(composition->second), boxes);
        for (math::Rect& box : boxes) {
            box = box.translated(origin);
        }
    }

    const float thickness = std::max(1.0F, ImGui::GetFontSize() / 14.0F);
    if (boxes == look.composition && thickness == look.compositionWidth) {
        return false;
    }

    look.composition.assign(boxes.begin(), boxes.end());
    look.compositionWidth = thickness;
    return true;
}

// A length limit counts code points and never cuts a character in half.
math::Rect TextEditor::getMenuTarget(const Look& look, const math::Rect& caret) {
    if (look.selection.empty()) {
        return caret;
    }

    math::Rect target = look.selection.front();
    for (const math::Rect& box : look.selection) {
        target = target.merged(box);
    }

    return target.translated(look.offset);
}

bool TextEditor::limit(std::string& value, int maxLength) {
    if (maxLength <= 0) {
        return false;
    }

    const std::size_t end = core::Utf8::getOffset(value, static_cast<std::size_t>(maxLength));
    if (end >= value.size()) {
        return false;
    }

    value.resize(end);
    return true;
}

} // namespace haylen::ui
