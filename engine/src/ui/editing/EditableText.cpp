#include "ui/editing/EditableText.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "haylen/core/Utf8.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

bool EditableText::handleKey(const KeyEvent& event) {
    if (!editingNow) {
        return false;
    }

    // A key goes up wherever the focus went, and only after the field took it down.
    if (!event.down) {
        return true;
    }

    // The native field types and moves the caret itself, and reports its return key, tab and escape as actions of the platform, while the keys that the app posts never reach it.
    if (nativeInput && !event.posted) {
        return input::EditingKeys::isNativeKey(event.key);
    }

    if (leadsList && (event.key == input::Key::Up || event.key == input::Key::Down)) {
        listSteps += event.key == input::Key::Up ? -1 : 1;
        return true;
    }

    if (event.key == input::Key::Escape) {
        if (!event.repeat) {
            steps.push_back({.kind = Step::Kind::Cancel});
        }

        return true;
    }

    if (event.key == input::Key::Enter || event.key == input::Key::KeypadEnter) {
        if (multiline) {
            steps.push_back({.kind = Step::Kind::Character, .character = U'\n'});
        } else if (!event.repeat) {
            steps.push_back({.kind = Step::Kind::Submit});
        }

        return true;
    }

    const std::optional<input::EditingKeys::Binding> binding = input::EditingKeys::find(event.key, event.modifiers, keys);

    // A key that types, such as the space, stays with the field, so it never ends the editing as the accept of the UI.
    if (!binding) {
        return input::EditingKeys::types(event.key, event.modifiers);
    }

    steps.push_back({.kind = Step::Kind::Command, .command = binding->command, .extend = binding->extend});
    return true;
}

// Characters below the space and delete are no text, such as the control characters that some systems report next to the keys that type them. A native field types its own characters, while the characters that the app posts never reach it.
bool EditableText::handleText(const TextEvent& event) {
    if (!editingNow || (nativeInput && !event.posted) || event.kind != TextEvent::Kind::Character) {
        return false;
    }

    if (event.character < U' ' || event.character == U'\x7F') {
        return false;
    }

    steps.push_back({.kind = Step::Kind::Character, .character = event.character});
    return true;
}

bool EditableText::handleAction(const ActionEvent& event) {
    const bool upright = event.action == NavigationInput::Action::Up || event.action == NavigationInput::Action::Down;
    const bool accept = event.action == NavigationInput::Action::Accept;
    const bool cancel = event.action == NavigationInput::Action::Cancel;

    // The keys of a keyboard stay with the field, so up, down and accept come from a gamepad or a remote, whose presses belong to the keyboard that a TV shows until it closes.
    const bool used = accept || (upright && (leadsList || !multiline));
    if (!editingNow || (!cancel && (!used || systemKeyboard))) {
        return false;
    }

    if (!event.down || event.cancelled) {
        return true;
    }

    if (upright && leadsList) {
        listSteps += event.action == NavigationInput::Action::Up ? -1 : 1;
    } else if (upright) {
        leaving = event.action == NavigationInput::Action::Up ? FocusDirection::Up : FocusDirection::Down;
    } else if (accept && multiline) {
        finishing = true;
    } else if (accept) {
        steps.push_back({.kind = Step::Kind::Submit});
    } else {
        steps.push_back({.kind = Step::Kind::Cancel});
    }

    return true;
}

math::Vec2 EditableText::getOrigin(math::Vec2 size, const math::Rect2D& area, math::Vec2 scroll, bool rightToLeft, bool multiline, bool centered) {
    float x = rightToLeft ? area.getRight() - size.x : area.x;
    if (isCentered(size, area, multiline, centered)) {
        x = area.x + (area.width - size.x) * 0.5F;
    }

    return {x + scroll.x, getTop(size.y, area, multiline) - scroll.y};
}

float EditableText::getTop(float height, const math::Rect2D& area, bool multiline) noexcept {
    return multiline ? area.y : area.y + (area.height - height) * 0.5F;
}

bool EditableText::isCentered(math::Vec2 size, const math::Rect2D& area, bool multiline, bool centered) noexcept {
    return centered && !multiline && size.x + kCaretMargin * 2.0F <= area.width;
}

math::Vec2 EditableText::getDistancePast(math::Vec2 point, const math::Rect2D& area) noexcept {
    return {point.x - std::clamp(point.x, area.x, area.getRight()), point.y - std::clamp(point.y, area.y, area.getBottom())};
}

// The lines of a field of many lines wrap at the width of its area, so its text only scrolls down and keeps the caret above the part `cover` of the area that the on-screen keyboard covers, while a field of one line scrolls to the left for left-to-right text and to the right for right-to-left text, and never further than its overflow.
void EditableText::follow(math::Vec2& scroll, math::Vec2 size, const math::Rect2D& caret, const math::Rect2D& area, float cover, bool rightToLeft, bool multiline) {
    if (multiline) {
        const float shownBottom = area.getBottom() - cover;
        if (caret.y < area.y) {
            scroll.y -= area.y - caret.y;
        } else if (caret.getBottom() > shownBottom) {
            scroll.y += caret.getBottom() - shownBottom;
        }

        bound(scroll, size, area, cover, rightToLeft, multiline);
        return;
    }

    if (caret.x > area.getRight() - kCaretMargin) {
        scroll.x -= caret.x - (area.getRight() - kCaretMargin);
    } else if (caret.x < area.x + kCaretMargin) {
        scroll.x += area.x + kCaretMargin - caret.x;
    }

    bound(scroll, size, area, cover, rightToLeft, multiline);
}

void EditableText::bound(math::Vec2& scroll, math::Vec2 size, const math::Rect2D& area, float cover, bool rightToLeft, bool multiline) {
    if (multiline) {
        scroll = {0.0F, std::clamp(scroll.y, 0.0F, std::max(0.0F, size.y + cover - area.height))};
        return;
    }

    const float overflow = std::max(0.0F, size.x + kCaretMargin * 2.0F - area.width);
    scroll.x = rightToLeft ? std::clamp(scroll.x, 0.0F, overflow) : std::clamp(scroll.x, -overflow, 0.0F);
}

// A mouse and a precise pen ask the field to edit where they went down, and a finger or a pen that scrolls as one only once it taps the field, as on a phone, so a drag that starts on the field scrolls the area around it, or where it held still long enough to select the word there.
std::optional<EditableText::EditingPress> EditableText::findEditingPress(const Context& context, ItemStack::Id id) {
    const Component* node = context.getDrawingNode();
    const std::optional<PointerState::Press>* press = node != nullptr ? &node->getPointerState().getPress() : nullptr;
    if (press == nullptr || !*press || (*press)->part != id || (*press)->button != input::MouseButton::Left) {
        return std::nullopt;
    }

    const PointerState::Press& found = **press;
    const bool touch = found.fingerLike;
    const bool word = touch && found.isHeld() && found.won == GestureArena::Gesture::LongPress;
    const bool starts = touch ? (found.tapped && found.over == id) || word : found.began;
    if (!starts) {
        return std::nullopt;
    }

    const int clicks = touch ? 1 : std::max(1, context.getBackend().getPointer().getButton().clicks);
    return EditingPress{.position = found.position, .clicks = clicks, .finger = touch, .word = word, .startTime = found.startTime};
}

std::optional<EditableText::EditingPress> EditableText::findFingerPress(const Context& context, ItemStack::Id id, double wordPress) {
    std::optional<EditingPress> found = findEditingPress(context, id);
    if (!found || !found->finger || (found->word && found->startTime == wordPress)) {
        return std::nullopt;
    }

    found->clicks = std::max(1, context.getBackend().getPointer().getButton().series);
    return found;
}

// The bar keeps inside the frame of the field, and the text leaves its lane. A field of many lines keeps the padding of a control above its first line, and a field of one line centers its line.
EditableText::Geometry EditableText::place(Context& context, const math::Rect2D& bounds, Theme::Surface surface, const Options& options, bool multiline, bool barShown) {
    Geometry geometry;
    geometry.frame = Surfaces::getFrame(context, surface);
    geometry.barArea = bounds.inset(geometry.frame);

    const math::Rect2D padded = bounds.inset(options.padding).inset(Surfaces::getPadding(context, surface));
    const float wholeStart = padded.x + options.reserveStart;
    const math::Rect2D reserved = math::Rect2D::fromMinMax({wholeStart, padded.y}, {std::max(wholeStart, padded.getRight() - options.reserveEnd), padded.getBottom()});
    const math::Rect2D whole = context.mirror(reserved, padded);
    geometry.inner = barShown ? Scrollbar::getContentBox(context, geometry.barArea, whole, false) : whole;

    const float paddingX = context.getMetric(Theme::Metric::ControlPaddingX) * 0.5F;
    const float paddingY = multiline ? context.getMetric(Theme::Metric::ControlPaddingY) : 0.0F;
    const math::Rect2D spaced = whole.inset({paddingX, paddingY, paddingX, paddingY});
    geometry.area = barShown ? Scrollbar::getContentBox(context, geometry.barArea, spaced, false) : spaced;
    return geometry;
}

// Text being typed fills its lines as far as they go, so the lines before the caret keep their words as it moves on.
text::Style EditableText::getTextStyle(Context& context, const Geometry& geometry, bool multiline) {
    text::Style style = Typography::getStyle(context, Theme::Font::Body, multiline ? std::max(1.0F, geometry.area.width) : -1.0F);
    style.balance = text::Balance::None;
    return style;
}

std::size_t EditableText::toView(std::size_t offset) const {
    return editing.getDocument().convert(offset, text::Document::Unit::Byte, text::Document::Unit::CodePoint);
}

// The place of the head of a range.
text::CaretPlace EditableText::toView(const text::Selection::Range& range) const {
    return {.position = toView(range.head), .endsRow = range.endsRow};
}

std::size_t EditableText::toDocument(std::size_t position) const {
    const text::Document& document = editing.getDocument();
    const std::size_t clamped = std::min(position, document.count(text::Document::Unit::CodePoint));
    return document.convert(clamped, text::Document::Unit::CodePoint, text::Document::Unit::Byte);
}

text::CaretPlace EditableText::hitTest(math::Vec2 point) const {
    const text::CaretPlace hit = view.hitTest(point - origin);
    return {.position = toDocument(hit.position), .endsRow = hit.endsRow};
}

void EditableText::describeText(platform::AccessibilityElement& element) const {
    const text::Selection::Range& range = editing.getSelection().getMain();
    element.value.assign(view.getShown());
    view.describeRuns(toView(range.getFrom()), toView(range.getTo()), element.text);
}

// The characters count as the runs of the text that the reader saw in the last frame, which the view still lays out, and the caret stands after the new text.
bool EditableText::replaceForReader(Context& context, std::string& value, std::pair<std::uint32_t, std::uint32_t> characters, std::string_view text) {
    view.describeRuns(0, 0, selectionRuns);
    const text::Document& document = editing.getDocument();
    const std::size_t from = toDocument(view.findCharacter(selectionRuns, characters.first));
    const std::size_t to = toDocument(view.findCharacter(selectionRuns, characters.second));
    std::string replaced = document.getText(0, from);
    replaced += text;
    const std::size_t caret = core::Utf8::countCodePoints(replaced);
    replaced += document.getText(to, document.size());

    if (editingNow) {
        note(context, editing.take(replaced, caret, caret, now));
        return false;
    }

    const bool changed = replaced != value;
    value = std::move(replaced);
    return changed;
}

void EditableText::selectForReader(Context& context, ItemStack::Id id, const math::Rect2D& bounds, std::string_view value, std::pair<std::uint32_t, std::uint32_t> characters) {
    if (!editingNow) {
        begin(context, id, bounds, value, false);
    }

    view.describeRuns(0, 0, selectionRuns);
    const std::size_t anchor = toDocument(view.findCharacter(selectionRuns, characters.first));
    const std::size_t head = toDocument(view.findCharacter(selectionRuns, characters.second));
    note(context, editing.select(text::Selection({{.anchor = anchor, .head = head}})));
}

// The field takes the focus the way a press focuses a control, or the way the navigation and the app focus one, which also brings it into view, and holds the active item of its window while it edits, so the focus never moves away under the keys that edit it.
void EditableText::begin(Context& context, ItemStack::Id id, const math::Rect2D& bounds, std::string_view value, bool pressed) {
    if (pressed) {
        context.getFocus().focusPressed(id, bounds);
    } else {
        context.getFocus().focus(id, bounds);
    }

    context.getItems().setActive(id);
    original.assign(value);
    blinkStart = now;
    editingNow = true;

    const std::optional<text::Selection> replaced = std::exchange(keptSelection, std::nullopt);
    if (pressed) {
        return;
    }

    // A field that the keyboard, a gamepad or the app starts selects its text, so what the person types replaces it, or puts the caret after it where the fields of the system do, as on a TV. A press places the caret where it lands, and a field that takes the place of one goes on with its selection.
    const text::Document& document = editing.getDocument();
    const std::size_t anchor = context.getBackend().getTextSession().isOpenedAtEnd() ? document.size() : 0;
    note(context, editing.select(replaced && replaced->fits(document) ? *replaced : text::Selection({{.anchor = anchor, .head = document.size()}})));
}

std::optional<text::Selection> EditableText::getEditedSelection() const {
    return editingNow ? std::optional(editing.getSelection()) : std::nullopt;
}

void EditableText::end(Context& context) {
    ItemStack& items = context.getItems();
    if (items.getActive() == item) {
        items.clearActive();
    }

    editingNow = false;
    dragged.reset();
    editing.setComposing(false);
    if (secure) {
        editing.forgetHistory();
    }
}

void EditableText::note(Context& context, const text::Editing::Result& result) {
    if (result.copied) {
        context.getBackend().getSystem().writeClipboard(*result.copied, {});
    }

    if (!result.isChanged()) {
        return;
    }

    changedThisFrame = true;
    blinkStart = now;
    if (result.textChanged) {
        textChanged = true;
        viewStale = true;
        context.getBackend().getTextSession().getHandles().hide();
    }
}

// A right click opens the edit menu of the field, which keeps a selection it lands inside and places the caret elsewhere. A handle that a finger drags moves the end it holds, or the caret. A press puts the caret under the pointer, or extends the selection to it with shift, two clicks select the word there and three its line, a finger held still selects the word and opens the edit menu, and a drag of the mouse extends the selection by the unit of its press. The mouse presses as its button goes down, and a finger once it lifts from a tap, so a drag of a finger scrolls and moves nothing. A finger shows the handles of touch editing, and the mouse hides them.
void EditableText::press(Context& context, const math::Rect2D& bounds, const std::optional<EditingPress>& pressed, std::optional<math::Vec2> menuPoint, bool menuStarts) {
    TextSession& session = context.getBackend().getTextSession();
    TextHandles& handles = session.getHandles();
    const PointerFrame& frame = context.getBackend().getPointer();
    dragged.reset();
    if (menuPoint) {
        handles.hide();
        session.notePress();
        const text::CaretPlace at = hitTest(*menuPoint);
        const text::Selection::Range& range = editing.getSelection().getMain();
        if (menuStarts || range.empty() || at.position < range.getFrom() || at.position > range.getTo()) {
            note(context, editing.press(at, 1, false));
        }

        session.requestEditMenu(*menuPoint);
        return;
    }

    if (const std::optional<TextHandles::Target> target = handles.takeTarget()) {
        const text::CaretPlace at = hitTest(target->point);
        const text::Selection::Range& range = editing.getSelection().getMain();
        const bool start = target->handle == TextHandles::Handle::Start;
        const std::size_t stays = start ? range.getTo() : range.getFrom();
        const std::size_t anchor = target->handle == TextHandles::Handle::Caret ? at.position : (target->first ? stays : range.anchor);
        note(context, editing.select(text::Selection({{.anchor = anchor, .head = at.position, .endsRow = at.endsRow}})));
        return;
    }

    if (handles.takeLetGo() && !editing.getSelection().getMain().empty()) {
        session.requestEditMenu(std::nullopt);
    }

    const PointerFrame::Button& button = frame.getButton();
    const std::optional<math::Vec2> pointer = frame.getPosition();
    const bool began = button.began && pointer && bounds.contains(*pointer);
    if (began || pressed) {
        session.notePress();
    }

    if (pressed || (began && !frame.isFingerLike())) {
        const bool finger = pressed && pressed->finger;
        if (finger) {
            handles.show();
        } else {
            handles.hide();
        }

        const bool word = pressed && pressed->word;
        const math::Vec2 point = pressed ? pressed->position : frame.getLastPosition();
        const int clicks = word ? 2 : (pressed ? pressed->clicks : std::max(1, button.clicks));
        const bool extend = !finger && clicks == 1 && button.modifiers.shift;
        note(context, editing.press(hitTest(point), clicks, extend));
        if (word) {
            session.requestEditMenu(std::nullopt);
        }

        return;
    }

    // The button may let go in the frame that brings the last moves, which the selection follows too.
    const bool left = button.lifted && (frame.getLastPosition() - button.start).getLengthSquared() >= kMouseDragDistance * kMouseDragDistance;
    const bool dragging = !frame.isFingerLike() && (left || frame.isDragging(input::MouseButton::Left, kMouseDragDistance)) && bounds.contains(button.start);
    if (!dragging) {
        return;
    }

    // The selection reaches the edge of the area along the axis that scrolls, and the text moves under it from there.
    handles.hide();
    const math::Vec2 point = frame.getLastPosition();
    const math::Vec2 past = getDistancePast(point, area);
    dragged = multiline ? math::Vec2{0.0F, past.y} : math::Vec2{past.x, 0.0F};
    note(context, editing.drag(hitTest(point - *dragged)));
    if (!dragged->isZero()) {
        context.requestFrame();
    }
}

// Each command runs on the text as it shows after the edits before it, and the edits after it land where it left the caret.
void EditableText::runNativeCommands(Context& context, TextSession& session) {
    while (const std::optional<input::EditingKeys::Binding> wanted = session.takeNativeCommand(item)) {
        if (leadsList && (wanted->command == text::Editing::Command::MoveUp || wanted->command == text::Editing::Command::MoveDown)) {
            listSteps += wanted->command == text::Editing::Command::MoveUp ? -1 : 1;
            note(context, session.synchronize(item, editing, false, now));
            continue;
        }

        if (viewStale) {
            view.update(context, editing.getDocument(), look.style, editing.getOptions().secret);
            viewStale = false;
        }

        session.getHandles().hide();
        const text::Editing::Result ran = editing.run(wanted->command, wanted->extend, {.view = &view, .page = area.height, .time = now});
        note(context, ran);
        note(context, session.synchronize(item, editing, ran.isChanged(), now));
    }
}

void EditableText::restore(Context& context) {
    const std::size_t end = core::Utf8::countCodePoints(original);
    note(context, editing.take(original, end, end, now));
}

// Characters that follow each other type as one insert, and every key that edits moves on screen through the view as the text shows after the steps before it.
void EditableText::applySteps(Context& context, bool& submitted, bool& cancelled) {
    std::string& typed = context.getFrameText();
    typed.clear();
    for (std::size_t index = 0; index < steps.size(); ++index) {
        const Step& step = steps[index];
        if (step.kind == Step::Kind::Character) {
            core::Utf8::append(typed, step.character);
            const bool more = index + 1 < steps.size() && steps[index + 1].kind == Step::Kind::Character;
            if (!more) {
                note(context, editing.insert(typed, now));
                typed.clear();
            }

            continue;
        }

        if (viewStale) {
            view.update(context, editing.getDocument(), look.style, editing.getOptions().secret);
            viewStale = false;
        }

        context.getBackend().getTextSession().getHandles().hide();
        if (step.kind == Step::Kind::Submit) {
            submitted = true;
        } else if (step.kind == Step::Kind::Cancel) {
            restore(context);
            cancelled = true;
        } else {
            const std::string clipboard = step.command == text::Editing::Command::Paste ? context.getBackend().getSystem().getClipboard() : std::string();
            const text::Editing::Surroundings around{.view = &view, .page = area.height, .clipboard = clipboard, .time = now};
            note(context, editing.run(step.command, step.extend, around));
        }
    }
}

// The wheel and a finger scroll the lines of a field of many lines, the scroll then keeps the caret of a field being edited in view, and the scroll bar moves the lines last. A field of one line that does not edit shows the start of its text.
math::Vec2 EditableText::scrollText(Context& context, ItemStack::Id id, const math::Rect2D& bounds, const Options& options, const Geometry& geometry, float overflow, bool barShown) {
    math::Vec2 next = scroll;

    // The lines that the on-screen keyboard covers scroll above it, as the content of every area that scrolls does.
    const float cover = multiline ? context.getBackend().getKeyboardCover(geometry.area) : 0.0F;
    const float reach = overflow + cover;
    if (multiline) {
        const bool hovered = context.getBackend().isPointerIn(bounds);
        next.y = static_cast<float>(options.scrolling->lines.update(context, id, bounds, reach, geometry.area.height, hovered, options.scrolling->physics));
    }

    const float wheeled = next.y;
    if (editingNow && dragged) {
        const float seconds = context.getDeltaSeconds();
        next += math::Vec2{-dragged->x, dragged->y} * (kDragScrollRate * seconds);
        bound(next, view.getSize(), geometry.area, cover, rightToLeft, multiline);
    } else if (editingNow) {
        const math::Vec2 shownOrigin = getOrigin(view.getSize(), geometry.area, next, rightToLeft, multiline, options.centered);
        const math::Rect2D caret = view.getCaret(toView(editing.getSelection().getMain())).main.translated(shownOrigin);
        follow(next, view.getSize(), caret, geometry.area, cover, rightToLeft, multiline);
    } else if (!multiline) {
        next = {};
    }

    if (barShown) {
        const float radius = Surfaces::getInnerRadius(context.getMetric(Theme::Metric::ControlRadius), rightToLeft ? geometry.frame.left : geometry.frame.right);
        if (const std::optional<double> offset = options.scrolling->bar.interact(context, geometry.barArea, false, false, next.y, reach, geometry.area.height, radius)) {
            next.y = static_cast<float>(*offset);
        }
    }

    // The caret and the bar move the lines at once.
    if (multiline && next.y != wheeled) {
        options.scrolling->lines.jumpTo(next.y);
    }

    return next;
}

// An empty field shows its placeholder where its text would start, in the muted color of its ink and on whole pixels across, and the caret keeps clear of the edge where it starts reading.
bool EditableText::keepText(Context& context, std::string_view placeholder, bool centered, math::Vec2 offset) {
    std::vector<TextView::Block>& blocks = shownBlocks;
    const bool empty = view.empty();
    std::string_view text = view.getShown();
    math::Vec2 at = origin;
    placeholderEdge.reset();
    if (empty) {
        text::Style ink = look.style;
        ink.color = context.getColor(Theme::Color::TextMuted);
        const std::shared_ptr<const text::Layout> laid = Typography::layout(context, Theme::Font::Body, placeholder, ink);
        const math::Vec2 placed = getOrigin(laid->size, area, {}, rightToLeft, multiline, centered);
        at = {LayoutContext::roundTo(placed.x, context.getBackend().getDensity().x), placed.y};
        text = placeholder;
        blocks.clear();
        blocks.push_back({.begin = 0, .end = placeholder.size(), .top = 0.0F});
        if (!placeholder.empty()) {
            placeholderEdge = rightToLeft ? at.x + laid->size.x : at.x;
        }
    } else {
        view.getBlocks(blocks);
    }

    const math::Vec2 recorded = at - offset;
    if (look.text == text && look.placeholder == empty && look.origin == recorded && look.paragraphs == blocks) {
        return false;
    }

    look.text.assign(text);
    look.placeholder = empty;
    look.origin = recorded;
    look.paragraphs.assign(blocks.begin(), blocks.end());
    return true;
}

bool EditableText::keepSelection(Context& context, math::Vec2 offset) {
    std::vector<math::Rect2D>& boxes = context.getSelectionBoxes();
    boxes.clear();
    const text::Selection::Range& range = editing.getSelection().getMain();
    if (editingNow && !range.empty()) {
        view.getSelection(toView(range.getFrom()), toView(range.getTo()), boxes);
        for (math::Rect2D& box : boxes) {
            box = box.translated(origin - offset);
        }
    }

    if (boxes == look.selection) {
        return false;
    }

    look.selection.assign(boxes.begin(), boxes.end());
    return true;
}

// The caret blinks with the time of the frames, which come at every change of the blink while it shows, and lights again at every change. The caret of an empty field stands before its placeholder with a caret width of room between them, so it never touches the first letter, and the platform shows its input method at it.
bool EditableText::keepCaret(Context& context, TextSession& session, math::Vec2 offset) {
    std::optional<math::Rect2D> shown;
    if (editingNow) {
        const float width = context.getMetric(Theme::Metric::CaretWidth);
        math::Rect2D caret = view.getCaret(toView(editing.getSelection().getMain())).main.translated(origin);
        if (placeholderEdge) {
            caret.x = *placeholderEdge + (rightToLeft ? width * 1.5F : -width * 1.5F);
        }

        context.requestFrameAfter(getCaretWait(now, blinkStart));
        if (isCaretShown(now, blinkStart)) {
            shown = math::Rect2D{caret.x - width * 0.5F, caret.y, width, caret.height}.translated(math::Vec2{} - offset);
        }

        session.setCaret({caret.x, caret.y, 1.0F, caret.height});
    }

    if (shown == look.caret) {
        return false;
    }

    look.caret = shown;
    return true;
}

bool EditableText::keepComposition(Context& context, const TextSession& session, ItemStack::Id id, math::Vec2 offset) {
    std::vector<math::Rect2D>& boxes = context.getSelectionBoxes();
    boxes.clear();
    const std::optional<std::pair<int, int>> composition = editingNow && !editing.getOptions().secret ? session.getComposition(id) : std::nullopt;
    if (composition) {
        view.getSelection(static_cast<std::size_t>(composition->first), static_cast<std::size_t>(composition->second), boxes);
        for (math::Rect2D& box : boxes) {
            box = box.translated(origin - offset);
        }
    }

    const float thickness = std::max(1.0F, look.style.size / 14.0F);
    if (boxes == look.composition && thickness == look.compositionWidth) {
        return false;
    }

    look.composition.assign(boxes.begin(), boxes.end());
    look.compositionWidth = thickness;
    return true;
}

// The handles follow the ends of the selection on the rows that show it, or the caret without one, as the field shows them in UI coordinates, within the area that shows its text.
void EditableText::placeHandles(TextSession& session, ItemStack::Id id, const Geometry& geometry) {
    if (!editingNow) {
        return;
    }

    const text::Selection::Range& range = editing.getSelection().getMain();
    const math::Rect2D caret = session.getCaretRect();
    if (range.empty()) {
        session.placeHandles(id, {.start = caret, .end = caret, .moving = caret, .clip = geometry.inner}, *this);
        return;
    }

    const math::Rect2D start = view.getCaret({.position = toView(range.getFrom())}).main.translated(origin);
    const math::Rect2D end = view.getCaret({.position = toView(range.getTo()), .endsRow = true}).main.translated(origin);
    const math::Rect2D& moving = range.anchor < range.head ? end : start;
    session.placeHandles(id, {.start = start, .end = end, .moving = moving, .clip = geometry.inner}, *this);
}

math::Rect2D EditableText::getMenuTarget(const Look& shown, const math::Rect2D& caret) {
    if (shown.selection.empty()) {
        return caret;
    }

    math::Rect2D target = shown.selection.front();
    for (const math::Rect2D& box : shown.selection) {
        target = target.merged(box);
    }

    return target.translated(shown.offset);
}

EditableText::Result EditableText::update(Context& context, const math::Rect2D& bounds, math::Vec2 offset, std::string& value, const Options& options) {
    const ItemStack::Id id = context.getId("##field");
    const bool secret = options.input.keyboard == platform::TextInput::Keyboard::Password;
    const platform::TextInput::ContentType content = options.input.contentType;
    secure = secret || content == platform::TextInput::ContentType::Password || content == platform::TextInput::ContentType::NewPassword;
    item = id;
    multiline = options.input.keyboard == platform::TextInput::Keyboard::Multiline;
    leadsList = options.leadsList;
    keys = input::EditingKeys::getConvention(context.getBackend().getSystem().getInfo().os);
    now = context.getTime();
    changedThisFrame = false;
    textChanged = false;
    rightToLeft = context.isRightToLeft();
    const bool wasEditing = editingNow;
    editingNow = context.getItems().getActive() == id;
    TextSession& session = context.getBackend().getTextSession();
    platform::TextInput::Options input = options.input;
    input.rowMoves = multiline || leadsList;
    const bool enabled = !context.isDisabled();
    if (enabled) {
        session.addField(id, context.getPointerPane(), bounds, context.getKeyboardLift(), input);
    }

    editing.setOptions({.multiline = multiline, .secret = secret, .maxLength = static_cast<std::size_t>(std::max(0, options.input.maxLength)), .allowed = options.allowed});

    // A value that the system filled in or the owner changed replaces the text, within the characters and the length limit of the field, and the field hands back what it keeps of it, such as the spaces that stand for the line breaks of a field of one line. The app gave that value, so what the field leaves out of it is no refusal.
    Result result{.item = id};
    result.changed = !editingNow && session.takeAutofill(id, value);
    if (const std::optional<TextSession::Replacement> replacement = session.takeReplacement(id)) {
        result.changed = replaceForReader(context, value, {replacement->start, replacement->end}, replacement->text) || result.changed;
    }
    if (value != kept) {
        const std::size_t limit = editing.getOptions().maxLength;
        kept = editing.prepare(value, limit != 0 ? std::optional(limit) : std::nullopt);
        static_cast<void>(editing.takeRefused());
        viewStale = editing.reset(kept) || viewStale;
        result.changed = result.changed || kept != value;
        value.assign(kept);
    }

    // A press on the field, a right click, the navigation, the return key of the field before it or the app start the editing, and a press anywhere else ends it.
    const Component* node = context.getDrawingNode();
    const bool hovered = node != nullptr && node->getPointerState().getHoveredPart() == id;
    if (hovered) {
        context.getBackend().setCursor(platform::Window::Cursor::IBeam);
    }

    const PointerFrame& pointer = context.getBackend().getPointer();
    const std::optional<math::Vec2> position = pointer.getPosition();
    const std::optional<math::Vec2> menuPoint = hovered && position && pointer.hasBegun(input::MouseButton::Right) && bounds.contains(*position) ? position : std::nullopt;
    // A press outside the field, a direction or an accept of a gamepad or a remote that leaves it, a focus that moves to another target, such as with Tab, and a field that the app disables end the editing.
    const std::optional<math::Vec2> began = pointer.hasAnyBegun() ? position : std::nullopt;
    const TargetId target = context.getFocus().getFocusedTarget();
    // A finger that lands and travels in one frame scrolls the area around the field in the same frame, so the press counts where the last frame showed the field.
    const bool pressedOutside = began && !bounds.contains(*began) && !session.getFieldBounds().contains(*began) && !session.isOnEditingControl(*began);
    // The keys and the text that came before it in the frame still reach the text.
    bool submitted = false;
    bool cancelled = false;
    const std::optional<FocusDirection> left = std::exchange(leaving, std::nullopt);
    const bool finished = std::exchange(finishing, false);
    if (editingNow && (!enabled || pressedOutside || left || finished || (target != 0 && target != id))) {
        applySteps(context, submitted, cancelled);
        steps.clear();
        note(context, session.takeLastEdit(id, editing, changedThisFrame, now));
        end(context);
        if (left) {
            context.getFocus().moveFrom(id, *left);
        }
    }

    const std::optional<EditingPress> pressed = editingNow ? findFingerPress(context, id, wordPress) : findEditingPress(context, id);
    bool menuStarts = false;
    if (!editingNow && enabled) {
        const bool activated = context.getFocus().takeActivation(id, true).pressed;
        if (pressed || menuPoint) {
            begin(context, id, bounds, value, true);
            menuStarts = menuPoint.has_value();
        } else if (session.takeFocus(id) || options.focus || activated) {
            begin(context, id, bounds, value, false);
        }
    }

    if (const std::optional<std::pair<std::uint32_t, std::uint32_t>> characters = session.takeSelection(id); characters && enabled) {
        selectForReader(context, id, bounds, value, *characters);
    }

    // A finger held still on the field being edited selects the word under it once for each press.
    if (pressed && pressed->word) {
        wordPress = pressed->startTime;
    }

    if (editingNow) {
        context.getItems().keepActive(id);
    }

    // The scroll bar that a field of many lines asks for shows from the frame after its text grew taller than its area, so the area never changes while the text lays out.
    const Theme::Surface surface = editingNow ? Theme::Surface::FieldFocused : Theme::Surface::Field;
    const bool barShown = multiline && options.scrolling->barWanted && overflowed;
    const Geometry geometry = place(context, bounds, surface, options, multiline, barShown);
    context.addPointerPart(bounds, id, false);
    area = geometry.area;
    look.style = getTextStyle(context, geometry, multiline);
    view.update(context, editing.getDocument(), look.style, secret);
    viewStale = false;
    origin = getOrigin(view.getSize(), area, scroll, rightToLeft, multiline, options.centered);

    // The presses apply before the keys, and the native field and the edit menus after both, as the platform answers the field that the UI published.
    if (editingNow) {
        press(context, bounds, pressed, menuPoint, menuStarts);
        applySteps(context, submitted, cancelled);
        note(context, session.synchronize(id, editing, changedThisFrame, now));
        runNativeCommands(context, session);
        if (const std::optional<platform::TextInput::Action> action = session.takeAction(id)) {
            if (action == platform::TextInput::Action::Cancel) {
                restore(context);
                cancelled = true;
            }

            submitted = submitted || action == platform::TextInput::Action::Submit;
            end(context);
        }
    }

    // A return key labelled `next` moves the editing to the next field of the form, as the keyboards of phones do, and submits the field that is the last of its form.
    if (submitted && options.input.returnKey == platform::TextInput::ReturnKey::Next && session.focusNextField()) {
        submitted = false;
        end(context);
    }

    steps.clear();
    nativeInput = editingNow && session.isNativeEditing();
    systemKeyboard = nativeInput && context.getBackend().getSystem().getInfo().deviceKind == platform::SystemInfo::DeviceKind::Tv;

    // The return key ends the editing of a field of one line, as the escape key and the cancel of a gamepad end the editing of every field.
    if (submitted || cancelled) {
        end(context);
    }

    if (viewStale) {
        view.update(context, editing.getDocument(), look.style, secret);
        viewStale = false;
    }

    if (textChanged) {
        const text::Document& document = editing.getDocument();
        value.clear();
        document.appendText(0, document.size(), value);
        kept.assign(value);
        result.changed = true;
    }

    session.setFieldText(id, value);
    if (submitted) {
        session.submit(id);
    }

    // The field shows its text from the shaped layout, scrolled so the caret stays in view, and lines that continue past the area fade out along its edges, as the content of the other areas that scroll does.
    const float overflow = std::max(0.0F, view.getSize().y - geometry.area.height);
    scroll = scrollText(context, id, bounds, options, geometry, overflow, barShown);
    if (multiline) {
        overflowed = overflow > 0.0F;
    }

    origin = getOrigin(view.getSize(), area, scroll, rightToLeft, multiline, options.centered);
    const math::Vec2 back = math::Vec2{} - offset;
    const std::optional<graphics2d::Renderer2D::Fade> fade = multiline ? ScrollFade::getEdges(context, geometry.inner, false, scroll.y, overflow - scroll.y) : std::nullopt;
    const math::Rect2D painted = bounds.translated(back);
    const math::Rect2D inner = geometry.inner.translated(back);
    const Theme::Surface shownSurface = editingNow ? Theme::Surface::FieldFocused : Theme::Surface::Field;

    result.refused = editing.takeRefused();
    result.submitted = submitted;
    result.cancelled = cancelled;
    result.ended = wasEditing && !editingNow;
    result.listSteps = std::exchange(listSteps, 0);
    if (look.surface != shownSurface || look.focused != editingNow || look.invalid != options.invalid || look.bounds != painted || look.inner != inner || look.barShown != barShown || !ScrollFade::isSame(look.fade, fade)) {
        look.surface = shownSurface;
        look.focused = editingNow;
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

    look.offset = offset;

    result.fieldChanged = keepText(context, options.placeholder, options.centered, offset) || result.fieldChanged;
    result.fieldChanged = keepComposition(context, session, id, offset) || result.fieldChanged;
    result.selectionChanged = keepSelection(context, offset);
    result.caretChanged = keepCaret(context, session, offset);
    placeHandles(session, id, geometry);
    if (session.isEditMenuRequested(id)) {
        session.placeEditMenu(getMenuTarget(look, session.getCaretRect()));
    }

    // The lines past what a field of many lines shows read with the directions while it has the focus without editing.
    const std::size_t firstTarget = context.getFocus().getTargetCount();
    context.getFocus().addTextTarget(id, bounds);
    Widgets::showFocusRing(context, bounds, id, context.getMetric(Theme::Metric::ControlRadius));
    if (multiline) {
        options.scrolling->lines.addFocus(context, id, area, firstTarget);
    }

    return result;
}

void EditableText::paint(Painter& painter, Context& context) const {
    paintField(painter, context, look, false);
}

void EditableText::paintAlone(Painter& painter, Context& context) const {
    paintField(painter, context, look, true);
}

void EditableText::paintSelection(Painter& painter, Context& context) const {
    paintSelection(painter, context, look);
}

void EditableText::paintCaret(Painter& painter, Context& context) const {
    paintCaret(painter, context, look);
}

void EditableText::paintBar(Painter& painter, Context& context) const {
    Scrollbar::paintLook(painter, context, look.bar);
}

void EditableText::paintLoupe(Painter& painter, Context& context) const {
    paintField(painter, context, look, true);
}

// The selection lies under the text and the caret over it, in the layers of the node or, for a field alone, in the same list, and the lines that continue past the area fade out along its edges.
void EditableText::paintField(Painter& painter, Context& context, const Look& shown, bool alone) {
    const Theme::Color border = shown.invalid ? Theme::Color::Danger : shown.focused ? Theme::Color::Focus : Theme::Color::Border;
    Surfaces::draw(painter, context, shown.surface, shown.bounds, context.getColor(Theme::Color::Raised), context.getColor(border));
    painter.pushClip(shown.inner);
    if (shown.fade) {
        painter.pushFade(shown.inner, *shown.fade);
    }

    if (alone) {
        paintSelection(painter, context, shown);
    } else {
        painter.drawLayer(PaintLayer::Selection);
    }

    text::Style ink = shown.style;
    const Theme::Color shade = shown.placeholder ? Theme::Color::TextMuted : Theme::Color::Text;
    ink.color = context.getColor(shown.invalid ? Theme::Color::DangerText : shade);
    const std::string_view text = shown.text;
    for (const TextView::Block& block : shown.paragraphs) {
        const std::string_view paragraph = text.substr(block.begin, block.end - block.begin);
        Typography::drawLayout(painter, context, Theme::Font::Body, paragraph, ink, shown.origin + math::Vec2{0.0F, block.top});
    }

    if (alone) {
        paintCaret(painter, context, shown);
    } else {
        painter.drawLayer(PaintLayer::Caret);
    }

    const math::Color underline = context.getColor(Theme::Color::Text);
    for (const math::Rect2D& box : shown.composition) {
        Widgets::line(painter, {box.x, box.getBottom() - 1.0F}, {box.getRight(), box.getBottom() - 1.0F}, shown.compositionWidth, underline);
    }

    if (shown.fade) {
        painter.popFade();
    }

    painter.popClip();
}

void EditableText::paintSelection(Painter& painter, Context& context, const Look& shown) {
    const math::Color color = context.getColor(Theme::Color::Selection);
    for (const math::Rect2D& box : shown.selection) {
        Surfaces::fill(painter, box, color, 0.0F);
    }
}

void EditableText::paintCaret(Painter& painter, Context& context, const Look& shown) {
    if (shown.caret) {
        Surfaces::fill(painter, *shown.caret, context.getColor(Theme::Color::Caret), 0.0F);
    }
}

bool EditableText::isCaretShown(double now, double moved) noexcept {
    const double lit = now - moved - kBlinkPause;
    return lit <= 0.0 || std::fmod(lit, kBlinkCycle) <= kBlinkShown;
}

// The caret lights through the pause and the shown part of the first cycle, so the pause ends with no change.
double EditableText::getCaretWait(double now, double moved) noexcept {
    const double lit = now - moved - kBlinkPause;
    if (lit <= 0.0) {
        return kBlinkShown - lit;
    }

    const double phase = std::fmod(lit, kBlinkCycle);
    return phase <= kBlinkShown ? kBlinkShown - phase : kBlinkCycle - phase;
}

// The field measures a line of its font where `update` places its text in bounds of the size, without a scroll bar and before the text scrolls.
float EditableText::getBaseline(Context& context, math::Vec2 size, const Options& options) {
    const bool lines = options.input.keyboard == platform::TextInput::Keyboard::Multiline;
    const Geometry geometry = place(context, {0.0F, 0.0F, size.x, size.y}, Theme::Surface::Field, options, lines, false);
    const float lineHeight = Typography::getLineHeight(context, Theme::Font::Body);
    return getTop(lineHeight, geometry.area, lines) + Widgets::getAscent(context, Theme::Font::Body);
}

} // namespace haylen::ui
