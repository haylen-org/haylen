#include "ui/components/inputs/TextEditor.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

void TextEditor::describe(KindBuilder<TextEditor>& builder) {
    builder.name("TextEditor").parts({"surface", "text", "gutter", "scrollbar"});
    describeEditor(builder);
}

// The editor keeps the document it leaves with its carets, history and scroll, and brings back the one it keeps under the name it shows next, or starts that one empty.
void TextEditor::readDocument(PropertyReader& reader, std::string_view name, Invalidation what) {
    if (!reader.has(name)) {
        return;
    }

    std::string next;
    reader.read(name, what, next);
    if (next == documentName) {
        return;
    }

    documents.insert_or_assign(documentName, Kept{.state = editing.save(), .place = restored ? *restored : getPlace()});
    const auto found = documents.find(next);
    if (found != documents.end()) {
        editing.restore(std::move(found->second.state));
        restored = found->second.place;
        documents.erase(found);
    } else {
        editing.restore({});
        restored = Place{};
    }

    documentName = std::move(next);
    replaceShown();
}

void TextEditor::replaceShown() {
    forgetMatches();
    view.reset();
    unseen.reset();
    viewStale = true;
    noteReplaced();
}

core::Json TextEditor::writeDocument(std::string_view) const {
    return documentName;
}

// A text that the GUI gives the editor replaces the text of its document with a new history and the caret at its start.
void TextEditor::readValue(PropertyReader& reader, std::string_view name, Invalidation what) {
    if (!reader.has(name)) {
        return;
    }

    std::string value;
    reader.read(name, what, value);
    resetText(value);
}

bool TextEditor::resetText(std::string_view value) {
    if (!editing.reset(value)) {
        return false;
    }

    static_cast<void>(editing.select(text::Selection::cursor(0)));
    restored = Place{};
    replaceShown();
    return true;
}

std::shared_ptr<const text::Layout> TextEditor::shapeLine(Context& context, std::size_t, std::string_view text, const text::Style& lineStyle) {
    return Typography::layout(context, font, text, lineStyle);
}

core::Json TextEditor::writeValue(std::string_view) const {
    return editing.getDocument().getText();
}

void TextEditor::readUndo(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    text::History::Options next;
    if (!value->is_null()) {
        const std::string_view example = "must be a table such as {pause = 0.5, limit = 200, memory = 8388608}, with the seconds within which typing joins one step, zero or more, the most steps that undo keeps and the bytes that they take, one or more";
        if (!value->is_object()) {
            reader.fail(name, example);
        }

        core::JsonValidator::requireKnownKeys(*value, {"pause", "limit", "memory"}, "\"" + std::string(getKind()) + ".undo\"");
        const auto pause = value->find("pause");
        const auto limit = value->find("limit");
        const auto memory = value->find("memory");
        const bool pauseFits = pause == value->end() || (pause->is_number() && pause->get<double>() >= 0.0);
        // clang-format off
        const auto fits = [value](core::Json::const_iterator count) {
            return count == value->end() || (count->is_number_integer() && count->get<std::int64_t>() > 0);
        };
        // clang-format on
        if (!pauseFits || !fits(limit) || !fits(memory)) {
            reader.fail(name, example);
        }

        next.pause = pause != value->end() ? pause->get<double>() : next.pause;
        next.limit = limit != value->end() ? limit->get<std::size_t>() : next.limit;
        next.memory = memory != value->end() ? memory->get<std::size_t>() : next.memory;
    }

    editing.setHistoryOptions(next);
}

core::Json TextEditor::writeUndo(std::string_view) const {
    const text::History::Options& options = editing.getHistory().getOptions();
    return core::Json{{"pause", options.pause}, {"limit", options.limit}, {"memory", options.memory}};
}

// A search is a table with the text of its query and how it compares, and a query without text or `null` searches nothing.
void TextEditor::readSearch(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    std::optional<Query> next;
    if (!value->is_null()) {
        if (!value->is_object()) {
            reader.fail(name, "must be a table with the text of its query in \"query\"");
        }

        core::JsonValidator::requireKnownKeys(*value, {"query", "matchCase", "wholeWord", "regex"}, "\"" + std::string(getKind()) + ".search\"");
        const auto text = value->find("query");
        if (text == value->end() || !text->is_string()) {
            reader.fail(name, "must be a table with the text of its query in \"query\"");
        }

        Query read{.text = text->get<std::string>(), .options = {}};
        for (const auto& [option, flag] : {std::pair{"matchCase", &read.options.matchCase}, std::pair{"wholeWord", &read.options.wholeWord}, std::pair{"regex", &read.options.regex}}) {
            const auto found = value->find(option);
            if (found != value->end() && !found->is_boolean()) {
                reader.fail(name, std::string("takes true or false in \"") + option + "\"");
            }

            *flag = found != value->end() && found->get<bool>();
        }

        if (!read.text.empty()) {
            next = std::move(read);
        }
    }

    query = std::move(next);
    forgetMatches();
    if (!query) {
        arrived = Searched{};
    }
}

core::Json TextEditor::writeSearch(std::string_view) const {
    if (!query) {
        return nullptr;
    }

    return core::Json{{"query", query->text}, {"matchCase", query->options.matchCase}, {"wholeWord", query->options.wholeWord}, {"regex", query->options.regex}};
}

bool TextEditor::isEditingCommand(text::Editing::Command command) noexcept {
    switch (command) {
    case text::Editing::Command::DeleteBackward:
    case text::Editing::Command::DeleteForward:
    case text::Editing::Command::DeleteWordBackward:
    case text::Editing::Command::DeleteWordForward:
    case text::Editing::Command::DeleteLineBackward:
    case text::Editing::Command::Cut:
    case text::Editing::Command::Paste:
    case text::Editing::Command::Undo:
    case text::Editing::Command::Redo:
        return true;
    default:
        return false;
    }
}

void TextEditor::command(Context& context, std::string_view name, const core::Json& arguments) {
    const bool bare = arguments.is_null() || (arguments.is_object() && arguments.empty());
    if (name == "goToLine") {
        const auto line = arguments.is_object() ? arguments.find("line") : arguments.end();
        if (line == arguments.end() || !line->is_number_integer() || line->get<std::int64_t>() < 1 || arguments.size() != 1) {
            throw std::invalid_argument("The \"goToLine\" command of a \"" + std::string(getKind()) + "\" takes a table with \"line\", the number of a line from 1.");
        }

        const text::Document& document = editing.getDocument();
        const std::size_t index = std::min(static_cast<std::size_t>(line->get<std::int64_t>() - 1), document.getLineCount() - 1);
        goTo(context, document.getLineStart(index));
        return;
    }

    if (name == "replace" || name == "replaceAll") {
        const auto text = arguments.is_object() ? arguments.find("text") : arguments.end();
        if (text == arguments.end() || !text->is_string() || arguments.size() != 1) {
            throw std::invalid_argument("The \"" + std::string(name) + "\" command of a \"" + std::string(getKind()) + "\" takes a table with \"text\", the text that replaces a match.");
        }

        if (viewStale) {
            refresh(context);
        }

        const std::string& replacement = text->get_ref<const std::string&>();
        note(context, readOnly ? text::Editing::Result{} : name == "replace" ? replaceMatch(replacement) : replaceMatches(replacement));
        following = true;
        invalidatePaint();
        return;
    }

    const bool searching = name == "findNext" || name == "findPrevious" || name == "selectMatches";
    const bool known = searching || name == "undo" || name == "redo" || name == "selectAll" || name == "markSaved" || name == "addCaretAbove" || name == "addCaretBelow";
    if (!known) {
        Component::command(context, name, arguments);
        return;
    }

    if (!bare) {
        throw std::invalid_argument("The \"" + std::string(name) + "\" command of a \"" + std::string(getKind()) + "\" takes no arguments.");
    }

    if (name == "markSaved") {
        editing.markSaved();
        return;
    }

    if (readOnly && (name == "undo" || name == "redo")) {
        return;
    }

    text::Editing::Result result;
    if (searching) {
        result = name == "selectMatches" ? selectMatches() : findMatch(name == "findPrevious");
    } else if (name == "addCaretAbove" || name == "addCaretBelow") {
        if (viewStale) {
            refresh(context);
        }

        result = addCaret(name == "addCaretBelow");
    } else {
        const text::Editing::Command run = name == "undo" ? text::Editing::Command::Undo : name == "redo" ? text::Editing::Command::Redo : text::Editing::Command::SelectAll;
        result = editing.run(run, false, {.time = context.getTime()});
    }

    note(context, std::move(result));
    following = true;
    invalidatePaint();
}

void TextEditor::goTo(Context& context, std::size_t offset) {
    note(context, editing.select(text::Selection::cursor(offset)));
    following = true;
    invalidatePaint();
}

math::Vec2 TextEditor::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY) * 2.0F;
    return {std::min(constraints.getAvailableWidth(), 640.0F), Typography::getLineHeight(context, font) * static_cast<float>(rows) + padding};
}

// The gutter holds the lane of the marks of a kind over the editor and fits the number of the last line in the digits of the font, with half a control padding on each side.
float TextEditor::getGutterWidth(Context& context) const {
    const float marks = getMarkWidth(context);
    if (!lineNumbers) {
        return marks;
    }

    std::size_t digits = 1;
    for (std::size_t lines = editing.getDocument().getLineCount(); lines >= 10; lines /= 10) {
        ++digits;
    }

    const float digit = Typography::measure(context, font, "0").x;
    return marks + digit * static_cast<float>(std::max<std::size_t>(digits, 2)) + context.getMetric(Theme::Metric::ControlPaddingX);
}

// The bar keeps inside the frame of the editor, the gutter stands on the side where its lines start, and the lines keep half a control padding across and a control padding along.
TextEditor::Geometry TextEditor::place(Context& context, const math::Rect2D& bounds, Theme::Surface surface, bool barShown) const {
    Geometry geometry;
    geometry.frame = Surfaces::getFrame(context, surface);
    geometry.barArea = bounds.inset(geometry.frame);

    const math::Rect2D padded = bounds.inset(getStylePadding()).inset(Surfaces::getPadding(context, surface));
    geometry.inner = barShown ? Scrollbar::getContentBox(context, geometry.barArea, padded, false) : padded;

    const float gutterWidth = getGutterWidth(context);
    // The lane at the start lies before the gutter, as the other document of a comparison does, and the lane at the end after the lines.
    const float room = std::max(0.0F, geometry.inner.width - gutterWidth);
    const float endWidth = std::min(getLaneWidth(context, Lane::End, room), room);
    const float startWidth = std::min(getLaneWidth(context, Lane::Start, room - endWidth), room - endWidth);
    const math::Rect2D startLane{geometry.inner.x, geometry.inner.y, startWidth, geometry.inner.height};
    const math::Rect2D gutter{geometry.inner.x + startWidth, geometry.inner.y, gutterWidth, geometry.inner.height};
    const math::Rect2D lines = math::Rect2D::fromMinMax({gutter.getRight(), geometry.inner.y}, {geometry.inner.getRight() - endWidth, geometry.inner.getBottom()});
    const math::Rect2D endLane{geometry.inner.getRight() - endWidth, geometry.inner.y, endWidth, geometry.inner.height};
    geometry.gutter = context.mirror(gutter, geometry.inner);
    geometry.text = context.mirror(lines, geometry.inner);
    geometry.startLane = context.mirror(startLane, geometry.inner);
    geometry.endLane = context.mirror(endLane, geometry.inner);

    const float paddingX = context.getMetric(Theme::Metric::ControlPaddingX) * 0.5F;
    const float paddingY = context.getMetric(Theme::Metric::ControlPaddingY);
    geometry.area = geometry.text.inset({paddingX, paddingY, paddingX, paddingY});
    return geometry;
}

std::size_t TextEditor::toView(std::size_t offset) const {
    return editing.getDocument().convert(offset, text::Document::Unit::Byte, text::Document::Unit::CodePoint);
}

// The place of the head of a range.
text::CaretPlace TextEditor::toView(const text::Selection::Range& range) const {
    return {.position = toView(range.head), .endsRow = range.endsRow};
}

std::size_t TextEditor::toDocument(std::size_t position) const {
    const text::Document& document = editing.getDocument();
    const std::size_t clamped = std::min(position, document.count(text::Document::Unit::CodePoint));
    return document.convert(clamped, text::Document::Unit::CodePoint, text::Document::Unit::Byte);
}

math::Vec2 TextEditor::getOrigin() const noexcept {
    return {area.x - static_cast<float>(scrollX), area.y - static_cast<float>(scrollY)};
}

text::CaretPlace TextEditor::hitTest(math::Vec2 point) const {
    const text::CaretPlace hit = view.hitTest(point - getOrigin());
    return {.position = toDocument(hit.position), .endsRow = hit.endsRow};
}

math::Rect2D TextEditor::getCaretBox(text::CaretPlace target) const {
    return view.getCaretBox({.position = toView(target.position), .endsRow = target.endsRow}).translated(getOrigin());
}

std::optional<std::size_t> TextEditor::findRestingOffset(Context& context) const {
    const PointerFrame& pointer = context.getBackend().getPointer();
    const std::optional<math::Vec2> position = pointer.getPosition();
    if (!position || pointer.isFingerLike() || pointer.isAnyDown() || !area.contains(*position) || viewStale) {
        return std::nullopt;
    }

    // The hit test answers the nearest character, which a pointer below the last line or beside the end of its line is far from.
    const text::CaretPlace hit = hitTest(*position);
    const math::Rect2D caret = getCaretBox(hit);
    const bool beside = position->y < caret.y || position->y > caret.getBottom() || std::fabs(position->x - caret.x) > caret.height;
    return beside ? std::nullopt : std::optional(hit.position);
}

void TextEditor::begin(Context& context, ItemStack::Id target, const math::Rect2D& bounds, bool pressed) {
    if (pressed) {
        context.getFocus().focusPressed(target, bounds);
    } else {
        context.getFocus().focus(target, bounds);
    }

    context.getItems().setActive(target);
    blinkStart = now;
    editingNow = true;

    const std::optional<text::Selection> kept = std::exchange(keptSelection, std::nullopt);
    if (!pressed && kept && kept->fits(editing.getDocument())) {
        note(context, editing.select(*kept));
    }
}

void TextEditor::saveKeptState(NodeStateStore::State& state) const {
    if (editingNow) {
        state.textSelection = editing.getSelection();
    }
}

void TextEditor::restoreKeptState(const NodeStateStore::State& state) {
    keptSelection = state.textSelection;
}

void TextEditor::end(Context& context) {
    if (isChoosing()) {
        note(context, choose(context, Choice::Close));
    }

    ItemStack& items = context.getItems();
    if (items.getActive() == item) {
        items.clearActive();
    }

    editingNow = false;
    editing.setComposing(false);
}

// The changes of every edit wait for the view, which takes them before it lays the document out again.
void TextEditor::note(Context& context, text::Editing::Result result) {
    if (result.copied) {
        context.getBackend().getSystem().writeClipboard(*result.copied, {});
    }

    if (!result.isChanged()) {
        return;
    }

    changedThisFrame = true;
    blinkStart = now;
    if (!result.textChanged) {
        noteSelection();
        return;
    }

    textChanged = true;
    viewStale = true;
    context.getBackend().getTextSession().getHandles().hide();
    if (result.changes && query) {
        mapMatches(*result.changes);
    }

    if (result.changes) {
        noteEdit(*result.changes);
    }

    if (result.changes && unseen) {
        unseen = unseen->compose(*result.changes);
    } else if (result.changes) {
        unseen = std::move(result.changes);
    }

    noteSelection();
}

// The line goes to the middle of the area, within the reach of the scroll.
void TextEditor::scrollToLane(Context& context, math::Vec2 point) {
    const std::optional<std::size_t> line = findLaneLine(point - look.offset);
    if (!line) {
        return;
    }

    moveTo(context, view.getTop(*line) - static_cast<double>(area.height) * 0.5);
    refresh(context);
}

double TextEditor::getReach(Context& context) const {
    const float shown = std::max(0.0F, area.height - context.getBackend().getKeyboardCover(area));
    return std::max(0.0, view.getHeight() - static_cast<double>(shown));
}

// Lines wider than the area leave room for the caret after their last character.
double TextEditor::getReachAcross(Context& context) const {
    const double past = static_cast<double>(view.getWidth()) - static_cast<double>(area.width);
    return wrap || past <= 0.0 ? 0.0 : past + getCaretMargin(context);
}

double TextEditor::getCaretMargin(Context& context) {
    return static_cast<double>(context.getMetric(Theme::Metric::CaretWidth)) * 2.0;
}

void TextEditor::moveTo(Context& context, double top) {
    scrolling.lines.setRange(getReach(context), area.height);
    scrolling.lines.jumpTo(top);
    scrollY = scrolling.lines.getOffset();
}

void TextEditor::moveAcrossTo(Context& context, double left) {
    across.setRange(getReachAcross(context), area.width);
    across.jumpTo(left);
    scrollX = across.getOffset();
}

TextEditor::Place TextEditor::getPlace() const {
    if (view.getHeight() <= 0.0) {
        return {};
    }

    const std::size_t line = view.findLine(scrollY);
    return {.line = line, .delta = scrollY - view.getTop(line), .left = scrollX};
}

// Lines that show for the first time take their measured heights and move the lines after them, so the place settles over a few passes, while a fling goes on around it.
void TextEditor::hold(Context& context, const Place& place) {
    const std::size_t line = std::min(place.line, editing.getDocument().getLineCount() - 1);
    for (int pass = 0; pass < kSettlePasses; ++pass) {
        const double reach = getReach(context);
        const double top = std::clamp(view.getTop(line) + place.delta, 0.0, reach);
        if (top == scrollY) {
            return;
        }

        scrolling.lines.setRange(reach, area.height);
        scrolling.lines.shift(top - scrollY);
        scrollY = top;
        refresh(context);
    }
}

void TextEditor::refresh(Context& context) {
    if (unseen) {
        view.edit(*unseen, editing.getDocument());
        unseen.reset();
    }

    view.update(context, *this, editing.getDocument(), font, style, scrollY, area.height);
    viewStale = false;
}

// A right click or a finger held still opens the edit menu of the editor. A press puts the caret under the pointer, or extends the selection to it with shift, two clicks select the word there and three its line, and a drag of the mouse extends the selection by the unit of its press. The mouse presses as its button goes down, and a finger once it lifts from a tap, so a drag of a finger scrolls and moves nothing, besides the lanes at the sides, which every pointer holds from its press. The Option key of Apple platforms and the Alt key of the others add a caret where the mouse presses instead, and with Shift too the drag selects the rectangle between the press and the pointer. A finger shows the handles of touch editing, and the mouse hides them.
void TextEditor::press(Context& context, const math::Rect2D& bounds, const std::optional<EditableText::EditingPress>& pressed, std::optional<math::Vec2> menuPoint) {
    TextSession& session = context.getBackend().getTextSession();
    const PointerFrame& frame = context.getBackend().getPointer();
    TextHandles& handles = session.getHandles();
    dragging = false;
    if (menuPoint && !readOnly) {
        handles.hide();
        session.notePress();
        const text::CaretPlace at = hitTest(*menuPoint);
        const text::Selection::Range& range = editing.getSelection().getMain();
        if (range.empty() || at.position < range.getFrom() || at.position > range.getTo()) {
            note(context, editing.press(at, 1, false));
        }

        session.requestEditMenu(*menuPoint);
        return;
    }

    // A handle that a finger drags moves the end of the main range that it holds, or the caret, which then stays the one range.
    if (const std::optional<TextHandles::Target> target = handles.takeTarget()) {
        const text::CaretPlace at = hitTest(target->point);
        const text::Selection::Range& range = editing.getSelection().getMain();
        const bool start = target->handle == TextHandles::Handle::Start;
        const std::size_t stays = start ? range.getTo() : range.getFrom();
        const std::size_t anchor = target->handle == TextHandles::Handle::Caret ? at.position : (target->first ? stays : range.anchor);
        note(context, editing.select(text::Selection({{.anchor = anchor, .head = at.position, .endsRow = at.endsRow}})));
        return;
    }

    if (handles.takeLetGo() && !editing.getSelection().getMain().empty() && !readOnly) {
        session.requestEditMenu(std::nullopt);
    }

    const PointerFrame::Button& button = frame.getButton();
    if (!button.down) {
        rectangleAnchor.reset();
    }

    const std::optional<math::Vec2> pointer = frame.getPosition();
    const bool began = button.began && pointer && bounds.contains(*pointer);
    if (began || pressed) {
        session.notePress();
        const math::Vec2 place = pressed ? pressed->position : *pointer;
        laneHeld = startArea.contains(place) ? std::optional(Lane::Start) : endArea.contains(place) ? std::optional(Lane::End) : std::nullopt;
        if (laneHeld == Lane::End) {
            scrollToLane(context, place);
        }
    }

    if (pressed || (began && !frame.isFingerLike())) {
        const bool finger = pressed && pressed->finger;
        if (finger && !readOnly) {
            handles.show();
        } else {
            handles.hide();
        }

        const bool word = pressed && pressed->word;
        const math::Vec2 point = pressed ? pressed->position : frame.getLastPosition();
        if (laneHeld) {
            return;
        }

        gutterHeld = gutterArea.contains(point) && pressGutter(context, view.findLine(point.y - getOrigin().y), point - look.offset);
        if (gutterHeld) {
            return;
        }

        const int clicks = word ? 2 : (pressed ? pressed->clicks : std::max(1, button.clicks));
        const input::KeyModifiers& modifiers = button.modifiers;
        const text::CaretPlace at = hitTest(point);
        rectangleAnchor.reset();
        if (!finger && clicks == 1 && modifiers.alt && modifiers.shift) {
            const text::Document& document = editing.getDocument();
            rectangleAnchor = std::pair{document.getLineOf(at.position), text::Selection::getColumn(document, at.position)};
            note(context, editing.select(text::Selection::cursor(at.position)));
            return;
        }

        if (!finger && clicks == 1 && modifiers.alt) {
            std::vector<text::Selection::Range> ranges = editing.getSelection().getRanges();
            ranges.push_back({.anchor = at.position, .head = at.position, .endsRow = at.endsRow});
            const std::size_t added = ranges.size() - 1;
            note(context, editing.select(text::Selection(std::move(ranges), added)));
            return;
        }

        note(context, editing.press(at, clicks, !finger && clicks == 1 && modifiers.shift));
        if (word && !readOnly) {
            session.requestEditMenu(std::nullopt);
        }

        return;
    }

    if (laneHeld && button.down) {
        if (*laneHeld == Lane::End) {
            scrollToLane(context, frame.getLastPosition());
        }

        return;
    }

    const bool dragged = !frame.isFingerLike() && button.down && frame.isDragging(input::MouseButton::Left, EditableText::kMouseDragDistance) && bounds.contains(button.start);
    if (!dragged || gutterHeld) {
        return;
    }

    handles.hide();
    const text::CaretPlace at = hitTest(scrollPast(context, frame.getLastPosition()));
    if (!rectangleAnchor) {
        note(context, editing.drag(at));
        return;
    }

    const text::Document& document = editing.getDocument();
    const text::Selection rectangle = text::Selection::rectangle(document, rectangleAnchor->first, rectangleAnchor->second, document.getLineOf(at.position), text::Selection::getColumn(document, at.position));
    if (rectangle != editing.getSelection()) {
        note(context, editing.select(rectangle));
    }
}

// The selection reaches the edge of the area, and the lines move under it from there with the time, so it goes as fast at any frame rate.
math::Vec2 TextEditor::scrollPast(Context& context, math::Vec2 point) {
    dragging = true;
    math::Vec2 past = EditableText::getDistancePast(point, area);
    if (wrap) {
        past.x = 0.0F;
    }

    if (past.isZero()) {
        return point;
    }

    const double step = static_cast<double>(EditableText::kDragScrollRate) * context.getDeltaSeconds();
    moveAcrossTo(context, scrollX + past.x * step);
    moveTo(context, scrollY + past.y * step);
    refresh(context);
    context.requestFrame();
    return point - past;
}

text::Editing::Result TextEditor::addCaret(bool down) {
    const text::Selection& selection = editing.getSelection();
    const std::vector<text::Selection::Range>& ranges = selection.getRanges();
    const text::Selection::Range& edge = down ? ranges.back() : ranges.front();
    const text::CaretPlace head = toView(edge);
    const text::CaretPlace reached = view.moveAlong(head, down, view.getCaretBox(head).x);
    const std::size_t moved = toDocument(reached.position);
    if (moved == edge.head) {
        return {};
    }

    std::vector<text::Selection::Range> next = ranges;
    next.push_back({.anchor = moved, .head = moved, .endsRow = reached.endsRow});
    const std::size_t added = next.size() - 1;
    return editing.select(text::Selection(std::move(next), added));
}

text::Editing::Result TextEditor::type(Context&, std::string_view typed) {
    return editing.insert(typed, now);
}

text::Editing::Result TextEditor::runCommand(text::Editing::Command command, bool extend, const text::Editing::Surroundings& around) {
    return editing.run(command, extend, around);
}

// Characters that follow each other type as one insert, every key that edits moves on screen through the lines as they show after the steps before it, and a read-only editor takes only the keys that move the carets and copy.
void TextEditor::applySteps(Context& context) {
    std::string& typed = context.getFrameText();
    typed.clear();
    for (std::size_t index = 0; index < steps.size(); ++index) {
        const Step& step = steps[index];
        if (step.kind == Step::Kind::Character) {
            if (readOnly) {
                continue;
            }

            core::Utf8::append(typed, step.character);
            const bool more = index + 1 < steps.size() && steps[index + 1].kind == Step::Kind::Character;
            if (!more) {
                note(context, type(context, typed));
                typed.clear();
            }

            continue;
        }

        if (viewStale) {
            refresh(context);
        }

        context.getBackend().getTextSession().getHandles().hide();
        if (step.kind == Step::Kind::Collapse) {
            collapse(context);
        } else if (step.kind == Step::Kind::Choose) {
            if (isChoosing()) {
                note(context, choose(context, step.choice));
            }
        } else if (step.kind == Step::Kind::AddCaret) {
            note(context, addCaret(step.down));
        } else if (!readOnly || !isEditingCommand(step.command)) {
            const std::string clipboard = step.command == text::Editing::Command::Paste ? context.getBackend().getSystem().getClipboard() : std::string();
            const text::Editing::Surroundings around{.view = &view, .page = area.height, .clipboard = clipboard, .time = now};
            note(context, runCommand(step.command, step.extend, around));
        }
    }

    following = following || (changedThisFrame && !steps.empty());
}

void TextEditor::takeNative(Context& context, const text::Editing::Result& taken) {
    // The kind hears of what was typed while the document holds it, before the edit that follows it.
    note(context, taken);
    if (taken.textChanged) {
        note(context, followNative(context, taken));
    }
}

// Each command runs on the lines as they show after the edits before it, and the edits after it land where it left the carets.
void TextEditor::runNativeCommands(Context& context, TextSession& session, ItemStack::Id editorId) {
    while (const std::optional<input::EditingKeys::Binding> wanted = session.takeNativeCommand(editorId)) {
        if (viewStale) {
            refresh(context);
        }

        session.getHandles().hide();
        text::Editing::Result ran = runCommand(wanted->command, wanted->extend, {.view = &view, .page = area.height, .time = now});
        const bool changed = ran.isChanged();
        note(context, std::move(ran));
        takeNative(context, session.synchronize(editorId, editing, changed, now));
    }
}

// The lines around a caret far from the ones that show take their measured heights only once the scroll reaches them, so the scroll follows it again until it settles.
void TextEditor::followCaret(Context& context) {
    for (int pass = 0; pass < kSettlePasses; ++pass) {
        const double before = scrollY;
        revealCaret(context);
        if (scrollY == before) {
            return;
        }

        refresh(context);
    }
}

// The scroll keeps the main caret inside the area, along the lines and, while they do not wrap, across them, clear of the edges where the lines fade out.
void TextEditor::revealCaret(Context& context) {
    const math::Rect2D caret = view.getCaretBox(toView(editing.getSelection().getMain()));
    const float cover = context.getBackend().getKeyboardCover(area);
    const double height = std::max(0.0, static_cast<double>(area.height - cover));
    double nextY = scrollY;
    if (caret.y < nextY) {
        nextY = caret.y;
    } else if (static_cast<double>(caret.getBottom()) > nextY + height) {
        nextY = static_cast<double>(caret.getBottom()) - height;
    }

    nextY = std::clamp(nextY, 0.0, getReach(context));
    if (nextY != scrollY) {
        moveTo(context, nextY);
    }

    const double fade = std::min(context.getMetric(Theme::Metric::ScrollFade), area.width * 0.25F);
    const double margin = std::max(getCaretMargin(context), fade);
    double nextX = scrollX;
    if (caret.x - margin < nextX) {
        nextX = caret.x - margin;
    } else if (caret.x + margin > nextX + area.width) {
        nextX = caret.x + margin - area.width;
    }

    nextX = std::clamp(nextX, 0.0, getReachAcross(context));
    if (nextX != scrollX) {
        moveAcrossTo(context, nextX);
    }
}

void TextEditor::render(Context& context, const math::Rect2D& bounds) {
    const ItemStack::Id editorId = context.getId("##editor");
    item = editorId;
    keys = input::EditingKeys::getConvention(context.getBackend().getSystem().getInfo().os);
    now = context.getTime();
    editingNow = context.getItems().getActive() == editorId;
    TextSession& session = context.getBackend().getTextSession();
    const platform::TextInput::Options input{.keyboard = platform::TextInput::Keyboard::Multiline, .capitalization = platform::TextInput::Capitalization::None, .autocorrect = false, .choosing = isChoosing(), .rowMoves = true};
    const bool enabled = !context.isDisabled();
    if (!readOnly && enabled) {
        session.addField(editorId, context.getPointerPane(), bounds, context.getKeyboardLift(), input, true);
    }

    // A press on the editor, a right click, the navigation or the app start the editing, and a press anywhere else, a focus that moves to another target or an app that disables the editor ends it.
    const Component* node = context.getDrawingNode();
    const bool pointed = node != nullptr && node->getPointerState().getHoveredPart() == editorId;
    if (pointed) {
        context.getBackend().setCursor(platform::Window::Cursor::IBeam);
    }

    const PointerFrame& pointer = context.getBackend().getPointer();
    const std::optional<math::Vec2> position = pointer.getPosition();
    const std::optional<math::Vec2> menuPoint = pointed && position && pointer.hasBegun(input::MouseButton::Right) && bounds.contains(*position) ? position : std::nullopt;
    const std::optional<math::Vec2> began = pointer.hasAnyBegun() ? position : std::nullopt;
    const TargetId target = context.getFocus().getFocusedTarget();
    // A finger that lands and travels in one frame scrolls the area around the editor in the same frame, so the press counts where the last frame showed the editor.
    const bool pressedOutside = began && !bounds.contains(*began) && !session.getFieldBounds().contains(*began) && !session.isOnEditingControl(*began) && !holdsPoint(*began);
    if (editingNow && (!enabled || pressedOutside || (target != 0 && target != editorId))) {
        // The keys and the text that came before it in the frame still reach the document.
        applySteps(context);
        steps.clear();
        takeNative(context, session.takeLastEdit(editorId, editing, changedThisFrame, now));
        end(context);
    }

    // The places that a screen reader names count the characters of the lines that it read, which are the ones that show until the document lays out again.
    const std::optional<text::Selection> selectedByReader = enabled ? takeReaderSelection(session, editorId) : std::nullopt;
    const std::optional<EditableText::EditingPress> pressed = editingNow ? EditableText::findFingerPress(context, editorId, wordPress) : EditableText::findEditingPress(context, editorId);
    if (!editingNow && enabled) {
        const bool activated = context.getFocus().takeActivation(editorId, true).pressed;
        if (pressed || menuPoint) {
            begin(context, editorId, bounds, true);
        } else if (session.takeFocus(editorId) || takeFocusRequest() || activated || selectedByReader) {
            begin(context, editorId, bounds, false);
        }
    }

    if (pressed && pressed->word) {
        wordPress = pressed->startTime;
    }

    if (editingNow) {
        context.getItems().keepActive(editorId);
    }

    // The scroll bar that the app asks for shows from the frame after the lines grew taller than the area, so the area never changes while the lines lay out.
    const Theme::Surface surface = editingNow ? Theme::Surface::FieldFocused : Theme::Surface::Field;
    const bool barShown = scrolling.barWanted && overflowed;
    const Geometry geometry = place(context, bounds, surface, barShown);
    context.addPointerPart(bounds, editorId, false);
    area = geometry.area;
    gutterArea = geometry.gutter;
    startArea = geometry.startLane;
    endArea = geometry.endLane;
    style = Typography::getStyle(context, font, wrap ? std::max(1.0F, area.width) : -1.0F);
    style.balance = text::Balance::None;

    // The lines keep the line at the top of the area where it is while the lines above it take their measured heights.
    const bool pointerInside = context.getBackend().isPointerIn(bounds);
    scrollY = scrolling.lines.update(context, editorId, bounds, getReach(context), area.height, pointerInside, scrolling.physics);
    const bool anchored = !viewStale && view.getHeight() > 0.0;
    const std::optional<Place> held = restored || !anchored ? restored : std::optional(getPlace());
    refresh(context);
    if (held) {
        hold(context, *held);
    }

    if (restored) {
        moveAcrossTo(context, restored->left);
        restored.reset();
    }

    // The lines that show may all be narrower than the ones that the person scrolled across, and the scroll stays where it is until it moves back.
    const double reachAcross = wrap ? 0.0 : std::max(getReachAcross(context), across.getOffset());
    scrollX = across.update(context, context.getId("##across"), bounds, reachAcross, area.width, pointerInside, scrolling.physics, true);

    if (selectedByReader) {
        note(context, editing.select(*selectedByReader));
    }

    if (const std::optional<TextSession::Replacement> replacement = session.takeReplacement(editorId); replacement && enabled && !readOnly) {
        replaceForReader(context, {replacement->start, replacement->end}, replacement->text);
    }

    // The presses apply before the keys, and the native field and the edit menu after both, as the platform answers the field that the UI published.
    if (editingNow) {
        press(context, bounds, pressed, menuPoint);
        applySteps(context);
        if (!readOnly) {
            takeNative(context, session.synchronize(editorId, editing, changedThisFrame, now));
            runNativeCommands(context, session, editorId);
            while (const std::optional<platform::TextInput::Action> action = session.takeAction(editorId)) {
                act(context, *action);
            }
        }
    }

    steps.clear();
    nativeInput = editingNow && !readOnly && session.isNativeEditing();
    if (viewStale) {
        refresh(context);
    }

    if (std::exchange(following, false) || (editingNow && changedThisFrame && !dragging)) {
        followCaret(context);
    }

    if (const std::optional<double> offset = barShown ? scrolling.bar.interact(context, geometry.barArea, false, false, scrollY, getReach(context), area.height, Surfaces::getInnerRadius(context.getMetric(Theme::Metric::ControlRadius), context.isRightToLeft() ? geometry.frame.left : geometry.frame.right)) : std::nullopt) {
        moveTo(context, *offset);
        refresh(context);
    }

    overflowed = view.getHeight() > area.height;
    if (textChanged) {
        context.playSound(Theme::Sound::Type);
        context.emit(*this, Changed{.saved = editing.getHistory().isSaved()});
    }

    selectionNotice.follow(context, *this, &editing.getSelection());

    changedThisFrame = false;
    textChanged = false;

    if (query && searchStale) {
        startSearch(context);
    }

    if (arrived) {
        const Searched searched = std::move(*arrived);
        arrived.reset();
        context.emit(*this, searched);
    }

    // The editor shows its lines moved by the scroll, and the lines that continue past the area fade out along its edges, as the content of the other areas that scroll does.
    const math::Vec2 offset = getBounds().getMin() - getLayoutBounds().getMin();
    const math::Vec2 back = math::Vec2{} - offset;
    const double maximum = std::max(0.0, view.getHeight() - area.height);
    const std::optional<graphics2d::Renderer2D::Fade> fade = ScrollFade::getEdges(context, geometry.inner, false, scrollY, maximum - scrollY);
    const std::optional<graphics2d::Renderer2D::Fade> sideFade = ScrollFade::getEdges(context, geometry.text, true, scrollX, getReachAcross(context) - scrollX);
    const math::Rect2D painted = bounds.translated(back);
    const math::Rect2D inner = geometry.inner.translated(back);
    const math::Rect2D gutter = geometry.gutter.translated(back);
    const math::Rect2D textBox = geometry.text.translated(back);
    const Theme::Surface shownSurface = editingNow ? Theme::Surface::FieldFocused : Theme::Surface::Field;
    bool fieldChanged = false;
    if (look.surface != shownSurface || look.focused != editingNow || look.bounds != painted || look.inner != inner || look.gutter != gutter || look.text != textBox || look.barShown != barShown || look.font != font || !ScrollFade::isSame(look.fade, fade) || !ScrollFade::isSame(look.sideFade, sideFade)) {
        look.surface = shownSurface;
        look.focused = editingNow;
        look.bounds = painted;
        look.inner = inner;
        look.gutter = gutter;
        look.text = textBox;
        look.barShown = barShown;
        look.font = font;
        look.fade = fade;
        look.sideFade = sideFade;
        fieldChanged = true;
    }

    const Scrollbar::Look bar = barShown ? scrolling.bar.getLook(offset, 1.0F) : Scrollbar::Look{.alpha = 0.0F};
    if (look.bar != bar) {
        look.bar = bar;
        invalidateHighlight();
    }

    look.offset = offset;

    prepareLines(context);
    fieldChanged = keepLines(context, geometry, offset) || fieldChanged;
    fieldChanged = keepLineLooks(context) || fieldChanged;
    fieldChanged = keepComposition(context, session, offset) || fieldChanged;
    if (fieldChanged) {
        invalidatePaint();
    }

    const bool matchesChanged = keepMatches(context, offset);
    const bool underlayChanged = keepUnderlay(context, offset);
    if (keepSelection(context, offset) || matchesChanged || underlayChanged) {
        recordSelection(context);
    }

    if (keepCarets(context, offset)) {
        recordCaret(context);
    }

    if (editingNow && !readOnly) {
        placeHandles(session, geometry);
    }

    if (editingNow && !readOnly && session.isEditMenuRequested(editorId)) {
        const math::Rect2D caret = view.getCaretBox(toView(editing.getSelection().getMain())).translated(getOrigin());
        session.placeEditMenu(caret);
    }

    describeText(context, editorId);
    context.getFocus().addTextTarget(editorId, bounds);
    Widgets::showFocusRing(context, bounds, editorId, context.getMetric(Theme::Metric::ControlRadius));
    renderPopups(context);
}

// The lines and the numbers of the gutter keep their storage from frame to frame, so a frame that shows the same lines allocates nothing.
bool TextEditor::keepLines(Context& context, const Geometry& geometry, math::Vec2 offset) {
    const std::span<const TextEditorView::Line> lines = view.getLines();
    const math::Vec2 origin = getOrigin() - offset;
    bool changed = look.style.size != style.size || look.style.maxWidth != style.maxWidth || look.lineCount != lines.size();
    look.style = style;
    look.style.color = context.getColor(Theme::Color::Text);
    if (look.lines.size() < lines.size()) {
        look.lines.resize(lines.size());
    }

    for (std::size_t index = 0; index < lines.size(); ++index) {
        const TextEditorView::Line& line = lines[index];
        ShownLine& shown = look.lines[index];
        const math::Vec2 at{origin.x, origin.y + static_cast<float>(line.top)};
        if (shown.text != line.text || shown.at != at) {
            shown.text.assign(line.text);
            shown.at = at;
            changed = true;
        }

        lineColors.clear();
        colorLine(context, line, lineColors);
        if (shown.colors != lineColors) {
            shown.colors.assign(lineColors.begin(), lineColors.end());
            changed = true;
        }
    }

    look.lineCount = lines.size();

    const std::size_t numbers = lineNumbers ? lines.size() : 0;
    if (look.numbers.size() < numbers) {
        look.numbers.resize(numbers);
    }

    const float marks = getMarkWidth(context);
    const math::Rect2D lane = context.mirror({geometry.gutter.x, geometry.gutter.y, marks, geometry.gutter.height}, geometry.gutter);
    changed = keepMarks(context, lane.translated(math::Vec2{} - offset), origin) || changed;
    changed = keepOverlay(context, offset) || changed;
    changed = keepLane(context, Lane::Start, geometry.startLane.translated(math::Vec2{} - offset), origin, scrollY, area.height) || changed;
    changed = keepLane(context, Lane::End, geometry.endLane.translated(math::Vec2{} - offset), origin, scrollY, area.height) || changed;
    const math::Rect2D numberArea = context.mirror({geometry.gutter.x + marks, geometry.gutter.y, geometry.gutter.width - marks, geometry.gutter.height}, geometry.gutter);
    const float right = numberArea.getRight() - context.getMetric(Theme::Metric::ControlPaddingX) * 0.5F - offset.x;
    std::string& label = context.getFrameText();
    for (std::size_t index = 0; index < numbers; ++index) {
        const TextEditorView::Line& line = lines[index];
        ShownNumber& shown = look.numbers[index];
        label.clear();
        std::format_to(std::back_inserter(label), "{}", line.index + 1);
        const math::Rect2D box = math::Rect2D::fromMinMax({numberArea.x - offset.x, origin.y + static_cast<float>(line.top)}, {right, origin.y + static_cast<float>(line.top) + line.height});
        if (shown.text != label || shown.box != box) {
            shown.text.assign(label);
            shown.box = box;
            changed = true;
        }
    }

    changed = changed || look.numberCount != numbers;
    look.numberCount = numbers;
    return changed;
}

// Only the ranges on the lines that show have boxes, so a document with many carets or matches costs the ones that show.
void TextEditor::appendBoxes(std::size_t from, std::size_t to, math::Vec2 offset, std::vector<math::Rect2D>& boxes) const {
    const std::span<const TextEditorView::Line> lines = view.getLines();
    if (lines.empty() || from == to || to < lines.front().begin || from > lines.back().end) {
        return;
    }

    const std::size_t first = boxes.size();
    view.getSelection(toView(from), toView(to), boxes);
    const math::Vec2 shift = getOrigin() - offset;
    for (std::size_t index = first; index < boxes.size(); ++index) {
        boxes[index] = boxes[index].translated(shift);
    }
}

bool TextEditor::keepBoxes(const std::vector<math::Rect2D>& boxes, std::vector<math::Rect2D>& kept) {
    if (boxes == kept) {
        return false;
    }

    kept.assign(boxes.begin(), boxes.end());
    return true;
}

bool TextEditor::keepSelection(Context& context, math::Vec2 offset) {
    std::vector<math::Rect2D>& boxes = context.getSelectionBoxes();
    boxes.clear();
    if (editingNow) {
        for (const text::Selection::Range& range : editing.getSelection().getRanges()) {
            appendBoxes(range.getFrom(), range.getTo(), offset, boxes);
        }
    }

    return keepBoxes(boxes, look.selection);
}

// The matches of the search mark the lines that show, from the first match that ends on them.
bool TextEditor::keepMatches(Context& context, math::Vec2 offset) {
    std::vector<math::Rect2D>& boxes = context.getSelectionBoxes();
    boxes.clear();
    const std::span<const TextEditorView::Line> lines = view.getLines();
    if (!lines.empty()) {
        const std::size_t end = lines.back().end;
        auto match = std::ranges::lower_bound(matches, lines.front().begin, std::less{}, &text::Search::Match::to);
        for (; match != matches.end() && match->from <= end; ++match) {
            appendBoxes(match->from, match->to, offset, boxes);
        }
    }

    return keepBoxes(boxes, look.matches);
}

// The matches follow an edit of the text until the search finds them again, and a match that the edit emptied goes.
void TextEditor::mapMatches(const text::ChangeSet& changes) {
    std::size_t kept = 0;
    for (const text::Search::Match& match : matches) {
        const std::size_t from = changes.map(match.from, text::ChangeSet::Side::After);
        const std::size_t to = changes.map(match.to, text::ChangeSet::Side::Before);
        if (from < to) {
            matches[kept++] = {.from = from, .to = to};
        }
    }

    matches.resize(kept);
    searchStale = true;
}

// A short document searches as the editor draws, and a long one on the task pool on a copy of its text, which costs nothing since a document never changes. Only the matches of the last search that started arrive, so a search that typing made old changes nothing.
void TextEditor::startSearch(Context& context) {
    searchStale = false;
    const std::uint64_t started = ++searchCount;
    const text::Document& document = editing.getDocument();
    if (document.size() <= kInlineSearch) {
        takeMatches(findMatches(document, *query));
        return;
    }

    searchPending = true;
    // clang-format off
    context.getJobs().run([document, searched = *query] { return findMatches(document, searched); }, [this, started](core::Result<Found> result) {
        if (started != searchCount) {
            return;
        }

        searchPending = false;
        if (!result.isOk()) {
            throw std::runtime_error(std::move(result).getFailure().message);
        }

        takeMatches(std::move(result).getValue());
        invalidatePaint();
    }, {.owner = getLifetime()});
    // clang-format on
}

TextEditor::Found TextEditor::findMatches(const text::Document& document, const Query& searched) {
    // clang-format off
    return Found::attempt([&] {
        std::vector<text::Search::Match> found;
        text::Search::findAll(document, searched.text, searched.options, found, 0, document.size(), kMatchLimit);
        return found;
    });
    // clang-format on
}

// The matches of another query or another document go at once, and the search runs again as the editor draws next.
void TextEditor::forgetMatches() {
    matches.clear();
    searchStale = query.has_value();
    searchPending = false;
    ++searchCount;
}

void TextEditor::takeMatches(Found found) {
    if (!found.isOk()) {
        matches.clear();
        arrived = Searched{.count = 0, .error = found.getFailure().what()};
        return;
    }

    matches = std::move(found).getValue();
    arrived = Searched{.count = static_cast<int>(matches.size()), .error = {}};
}

void TextEditor::settleMatches() {
    if (!searchStale && !searchPending) {
        return;
    }

    ++searchCount;
    searchStale = false;
    searchPending = false;
    takeMatches(findMatches(editing.getDocument(), *query));
}

// The event `search` already told why such a query finds nothing, so a person who asks for its next match only finds none.
bool TextEditor::isSearchable(const Query& searched) {
    std::vector<text::Search::Match> found;
    try {
        text::Search::findAll(text::Document(), searched.text, searched.options, found);
    } catch (const std::invalid_argument&) {
        return false;
    }

    return true;
}

const TextEditor::Query& TextEditor::requireQuery(std::string_view command) const {
    if (!query) {
        throw std::invalid_argument("The \"" + std::string(command) + "\" command of a \"" + std::string(getKind()) + "\" needs a query in its property \"search\".");
    }

    return *query;
}

// The next match starts at the end of the main range or after it, and the previous one ends at its start or before it, and both go on from the other end of the document.
text::Editing::Result TextEditor::findMatch(bool backward) {
    const Query& searched = requireQuery(backward ? "findPrevious" : "findNext");
    if (!isSearchable(searched)) {
        return {};
    }

    const text::Document& document = editing.getDocument();
    const text::Selection::Range& range = editing.getSelection().getMain();
    const std::optional<text::Search::Match> found = backward ? text::Search::findPrevious(document, searched.text, range.getFrom(), searched.options) : text::Search::findNext(document, searched.text, range.getTo(), searched.options);
    if (!found) {
        return {};
    }

    return editing.select(text::Selection({{.anchor = found->from, .head = found->to}}));
}

// Every match takes a range of its own, and the main range is the first match from the main caret on.
text::Editing::Result TextEditor::selectMatches() {
    if (!isSearchable(requireQuery("selectMatches"))) {
        return {};
    }

    settleMatches();
    if (matches.empty()) {
        return {};
    }

    const std::size_t head = editing.getSelection().getMain().getFrom();
    std::vector<text::Selection::Range> ranges;
    ranges.reserve(matches.size());
    for (const text::Search::Match& match : matches) {
        ranges.push_back({.anchor = match.from, .head = match.to});
    }

    const auto main = std::ranges::lower_bound(matches, head, std::less{}, &text::Search::Match::from);
    const auto index = main == matches.end() ? std::size_t{0} : static_cast<std::size_t>(main - matches.begin());
    return editing.select(text::Selection(std::move(ranges), index));
}

// A main range that holds a match takes its replacement, with the groups of a regular expression, and the next match is selected after it. A main range that holds none moves to the next match first, so the person sees what a replace changes.
text::Editing::Result TextEditor::replaceMatch(std::string_view replacement) {
    const Query& searched = requireQuery("replace");
    if (!isSearchable(searched)) {
        return {};
    }

    const text::Document& document = editing.getDocument();
    const text::Selection::Range& range = editing.getSelection().getMain();
    const std::optional<text::Search::Match> held = text::Search::findNext(document, searched.text, range.getFrom(), searched.options, false);
    if (!held || held->from != range.getFrom() || held->to != range.getTo()) {
        return findMatch(false);
    }

    const std::string text = text::Search::expand(document, searched.text, searched.options, *held, replacement);
    const std::size_t end = held->from + text.size();
    text::Editing::Result result = editing.replace(held->from, held->to, text, text::Selection::cursor(end), text::Transaction::Kind::Command, now);
    result.merge(findMatch(false));
    return result;
}

// Every match takes its replacement in one step of undo, and the carets follow the text they stood in.
text::Editing::Result TextEditor::replaceMatches(std::string_view replacement) {
    const Query& searched = requireQuery("replaceAll");
    if (!isSearchable(searched)) {
        return {};
    }

    settleMatches();
    if (matches.empty()) {
        return {};
    }

    const text::Document& document = editing.getDocument();
    std::vector<text::ChangeSet::Change> changes;
    changes.reserve(matches.size());
    for (const text::Search::Match& match : matches) {
        changes.push_back({.from = match.from, .to = match.to, .text = text::Search::expand(document, searched.text, searched.options, match, replacement)});
    }

    const text::Selection after = editing.getSelection().map(text::ChangeSet(document.size(), changes));
    return editing.replace(std::move(changes), after, text::Transaction::Kind::Command, now);
}

// Every caret blinks together with the time of the frames, which come at every change of the blink while they show, and lights again at every change. The platform shows its input method at the main caret.
bool TextEditor::keepCarets(Context& context, math::Vec2 offset) {
    std::vector<math::Rect2D>& carets = context.getSelectionBoxes();
    carets.clear();
    if (editingNow) {
        const float width = context.getMetric(Theme::Metric::CaretWidth);
        const math::Rect2D main = view.getCaretBox(toView(editing.getSelection().getMain())).translated(getOrigin());
        context.getBackend().getTextSession().setCaret({main.x, main.y, 1.0F, main.height});
        context.requestFrameAfter(EditableText::getCaretWait(now, blinkStart));
        if (EditableText::isCaretShown(now, blinkStart)) {
            for (const text::Selection::Range& range : editing.getSelection().getRanges()) {
                const math::Rect2D caret = view.getCaretBox(toView(range)).translated(getOrigin() - offset);
                carets.push_back({caret.x - width * 0.5F, caret.y, width, caret.height});
            }
        }
    }

    if (carets == look.carets) {
        return false;
    }

    look.carets.assign(carets.begin(), carets.end());
    return true;
}

bool TextEditor::keepComposition(Context& context, const TextSession& session, math::Vec2 offset) {
    std::vector<math::Rect2D>& boxes = context.getSelectionBoxes();
    boxes.clear();
    const std::optional<std::pair<int, int>> composition = editingNow ? session.getComposition(item) : std::nullopt;
    if (composition) {
        view.getSelection(static_cast<std::size_t>(composition->first), static_cast<std::size_t>(composition->second), boxes);
        for (math::Rect2D& box : boxes) {
            box = box.translated(getOrigin() - offset);
        }
    }

    const float thickness = std::max(1.0F, style.size / 14.0F);
    if (boxes == look.composition && thickness == look.compositionWidth) {
        return false;
    }

    look.composition.assign(boxes.begin(), boxes.end());
    look.compositionWidth = thickness;
    return true;
}

// The handles follow the ends of the main range as the lines show them, or the main caret without a selection.
void TextEditor::placeHandles(TextSession& session, const Geometry& geometry) const {
    const text::Selection::Range& range = editing.getSelection().getMain();
    const math::Rect2D caret = session.getCaretRect();
    if (range.empty()) {
        session.placeHandles(item, {.start = caret, .end = caret, .moving = caret, .clip = geometry.text}, *this);
        return;
    }

    const math::Vec2 origin = getOrigin();
    const math::Rect2D start = view.getCaretBox({.position = toView(range.getFrom())}).translated(origin);
    const math::Rect2D end = view.getCaretBox({.position = toView(range.getTo()), .endsRow = true}).translated(origin);
    const math::Rect2D& moving = range.anchor < range.head ? end : start;
    session.placeHandles(item, {.start = start, .end = end, .moving = moving, .clip = geometry.text}, *this);
}

// The selection lies under the lines and the carets over them, in the layers of the node, the lines keep beside the gutter as they scroll across, and the lines and their numbers that continue past the area fade out along its edges.
void TextEditor::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    paintEditor(painter, context, false);
    painter.drawLayer(PaintLayer::Highlight);
    recordSelection(context);
    recordCaret(context);
}

void TextEditor::paintLoupe(Painter& painter, Context& context) const {
    paintEditor(painter, context, true);
}

void TextEditor::paintEditor(Painter& painter, Context& context, bool alone) const {
    const Theme::Color border = look.focused ? Theme::Color::Focus : Theme::Color::Border;
    Surfaces::draw(painter, context, look.surface, look.bounds, context.getColor(Theme::Color::Raised), context.getColor(border));
    painter.pushClip(look.inner);
    if (look.fade) {
        painter.pushFade(look.inner, *look.fade);
    }

    const math::Color muted = context.getColor(Theme::Color::TextMuted);
    for (std::size_t index = 0; index < look.numberCount; ++index) {
        const ShownNumber& number = look.numbers[index];
        Typography::drawAligned(painter, context, look.font, number.box, muted, number.text, Alignment::End);
    }

    paintMarks(painter, context);
    paintLanes(painter, context);

    painter.pushClip(look.text);
    if (look.sideFade) {
        painter.pushFade(look.text, *look.sideFade);
    }

    if (alone) {
        paintSelection(painter, context);
    } else {
        painter.drawLayer(PaintLayer::Selection);
    }

    for (std::size_t index = 0; index < look.lineCount; ++index) {
        const ShownLine& line = look.lines[index];
        if (!paintLine(painter, context, index, line.at)) {
            Typography::drawLayout(painter, context, look.font, line.text, look.style, line.at, line.colors);
        }
    }

    paintOverlay(painter, context);

    if (alone) {
        paintCarets(painter, context);
    } else {
        painter.drawLayer(PaintLayer::Caret);
    }

    const math::Color underline = context.getColor(Theme::Color::Text);
    for (const math::Rect2D& box : look.composition) {
        Widgets::line(painter, {box.x, box.getBottom() - 1.0F}, {box.getRight(), box.getBottom() - 1.0F}, look.compositionWidth, underline);
    }

    if (look.sideFade) {
        painter.popFade();
    }

    painter.popClip();
    if (look.fade) {
        painter.popFade();
    }

    painter.popClip();
}

void TextEditor::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Scrollbar::paintLook(painter, paintContext.getContext(), look.bar);
}

// The matches of the search lie under the selection, so a selected match shows as selected.
void TextEditor::recordSelection(Context& context) {
    Painter painter(beginLayer(PaintLayer::Selection));
    paintSelection(painter, context);
}

void TextEditor::paintSelection(Painter& painter, Context& context) const {
    const math::Color found = context.getColor(Theme::Color::WarningBackground);
    for (const math::Rect2D& box : look.matches) {
        Surfaces::fill(painter, box, found, 0.0F);
    }

    paintUnderlay(painter, context);

    const math::Color color = context.getColor(Theme::Color::Selection);
    for (const math::Rect2D& box : look.selection) {
        Surfaces::fill(painter, box, color, 0.0F);
    }
}

void TextEditor::recordCaret(Context& context) {
    Painter painter(beginLayer(PaintLayer::Caret));
    paintCarets(painter, context);
}

void TextEditor::paintCarets(Painter& painter, Context& context) const {
    const math::Color color = context.getColor(Theme::Color::Caret);
    for (const math::Rect2D& caret : look.carets) {
        Surfaces::fill(painter, caret, color, 0.0F);
    }
}

// The escape key leaves one caret, or ends the editing with one, so a second escape and then the tab key move the focus on, while the tab key itself types a tab. A caret is added above or below with the Command and Option keys and an arrow on Apple platforms, and with Control, Alt and an arrow elsewhere.
bool TextEditor::handleKey(InputContext&, const KeyEvent& event) {
    if (!editingNow) {
        return false;
    }

    if (!event.down) {
        return true;
    }

    // The native field types and moves the caret itself, while the keys that the app posts never reach it.
    if (nativeInput && !event.posted) {
        return input::EditingKeys::isNativeKey(event.key);
    }

    if (const std::optional<Choice> choice = isChoosing() ? findChoice(event) : std::nullopt) {
        steps.push_back({.kind = Step::Kind::Choose, .choice = *choice});
        return true;
    }

    const input::KeyModifiers& modifiers = event.modifiers;
    if (event.key == input::Key::Escape) {
        if (!event.repeat) {
            steps.push_back({.kind = Step::Kind::Collapse});
        }

        return true;
    }

    if (event.key == input::Key::Enter || event.key == input::Key::KeypadEnter) {
        steps.push_back({.kind = Step::Kind::Character, .character = U'\n'});
        return true;
    }

    const bool plain = !modifiers.shift && !modifiers.control && !modifiers.alt && !modifiers.super;
    if (event.key == input::Key::Tab && plain) {
        steps.push_back({.kind = Step::Kind::Character, .character = U'\t'});
        return true;
    }

    const bool vertical = event.key == input::Key::Up || event.key == input::Key::Down;
    const bool appleCaret = keys != input::EditingKeys::Convention::Standard && modifiers.super && modifiers.alt && !modifiers.control;
    const bool standardCaret = keys != input::EditingKeys::Convention::Apple && modifiers.control && modifiers.alt && !modifiers.super;
    if (vertical && !modifiers.shift && (appleCaret || standardCaret)) {
        steps.push_back({.kind = Step::Kind::AddCaret, .down = event.key == input::Key::Down});
        return true;
    }

    const std::optional<input::EditingKeys::Binding> binding = input::EditingKeys::find(event.key, event.modifiers, keys);
    if (!binding) {
        return false;
    }

    steps.push_back({.kind = Step::Kind::Command, .command = binding->command, .extend = binding->extend});
    return true;
}

// Characters below the space and delete are no text, such as the control characters that some systems report next to the keys that type them.
bool TextEditor::handleText(InputContext&, const TextEvent& event) {
    if (!editingNow || (nativeInput && !event.posted) || event.kind != TextEvent::Kind::Character) {
        return false;
    }

    if (event.character < U' ' || event.character == U'\x7F') {
        return false;
    }

    steps.push_back({.kind = Step::Kind::Character, .character = event.character});
    return true;
}

bool TextEditor::handleAction(InputContext&, const ActionEvent& event) {
    if (!editingNow || event.action != NavigationInput::Action::Cancel) {
        return false;
    }

    if (event.down && !event.cancelled) {
        steps.push_back(isChoosing() ? Step{.kind = Step::Kind::Choose, .choice = Choice::Close} : Step{.kind = Step::Kind::Collapse});
    }

    return true;
}

// The arrows move in the list, the return and tab keys accept the chosen row and the escape key closes the list, each without a modifier.
std::optional<TextEditor::Choice> TextEditor::findChoice(const KeyEvent& event) noexcept {
    const input::KeyModifiers& modifiers = event.modifiers;
    if (modifiers.shift || modifiers.control || modifiers.alt || modifiers.super) {
        return std::nullopt;
    }

    switch (event.key) {
    case input::Key::Up:
        return Choice::Previous;
    case input::Key::Down:
        return Choice::Next;
    case input::Key::Enter:
    case input::Key::KeypadEnter:
    case input::Key::Tab:
        return Choice::Accept;
    case input::Key::Escape:
        return Choice::Close;
    default:
        return std::nullopt;
    }
}

std::optional<TextEditor::Choice> TextEditor::findChoice(platform::TextInput::Action action) noexcept {
    switch (action) {
    case platform::TextInput::Action::PreviousChoice:
        return Choice::Previous;
    case platform::TextInput::Action::NextChoice:
        return Choice::Next;
    case platform::TextInput::Action::Choose:
        return Choice::Accept;
    case platform::TextInput::Action::Cancel:
        return Choice::Close;
    default:
        return std::nullopt;
    }
}

// The keys do in the native field what they do without one: the ones of the list choose while it shows, tab types a tab and escape leaves one caret or ends the editing. A choice that comes after the list closed does nothing.
void TextEditor::act(Context& context, platform::TextInput::Action action) {
    using Action = platform::TextInput::Action;
    const std::optional<Choice> choice = findChoice(action);
    if (choice && isChoosing()) {
        note(context, choose(context, *choice));
    } else if (action == Action::Cancel) {
        collapse(context);
    } else if (action == Action::Next) {
        note(context, type(context, "\t"));
    } else if (!choice) {
        end(context);
    }
}

void TextEditor::collapse(Context& context) {
    const text::Selection& selection = editing.getSelection();
    if (selection.size() > 1) {
        note(context, editing.select(text::Selection({selection.getMain()})));
    } else {
        end(context);
    }
}

// A finger or a pen held still selects the word under it, and a pen scrolls the lines as a finger does unless the app turns that off.
GestureInterest TextEditor::getGestureInterest(const PointerEvent& down) const {
    return {.tap = true, .longPress = down.isOnScreen(), .penScrolls = penScrolls};
}

bool TextEditor::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    using Element = platform::AccessibilityElement;
    element.role = Element::Role::TextField;
    element.actions = Element::Activate | Element::SetSelection | (readOnly ? 0 : Element::ReplaceText);
    return true;
}

// A screen reader reads the lines that show and a page around them, since a long document read whole would be far more than a person listens to at once, and the lines follow the caret as the reader moves it. The element takes them once the frame edited and scrolled them.
void TextEditor::describeText(Context& context, ItemStack::Id editorId) {
    AccessibilityTree& accessibility = context.getAccessibility();
    if (platform::AccessibilityElement* element = accessibility.findDrawnElement()) {
        const text::Selection::Range& range = editing.getSelection().getMain();
        view.describe(toView(range.getFrom()), toView(range.getTo()), element->value, element->text);
        accessibility.offerScroll(editorId, false, false, scrollY, getReach(context), area.height);
    }
}

std::optional<text::Selection> TextEditor::takeReaderSelection(TextSession& session, ItemStack::Id editorId) const {
    const std::optional<std::pair<std::uint32_t, std::uint32_t>> characters = session.takeSelection(editorId);
    if (!characters || viewStale) {
        return std::nullopt;
    }

    return text::Selection({{.anchor = toDocument(view.findCharacter(characters->first)), .head = toDocument(view.findCharacter(characters->second))}});
}

// The new text takes the place of what the reader read, which is one step of undo, and the caret stands after it.
void TextEditor::replaceForReader(Context& context, std::pair<std::uint32_t, std::uint32_t> characters, std::string_view text) {
    if (viewStale) {
        refresh(context);
    }

    const std::size_t from = toDocument(view.findCharacter(characters.first));
    const std::size_t to = toDocument(view.findCharacter(characters.second));
    note(context, editing.replace(from, to, text, text::Selection::cursor(from + text.size()), text::Transaction::Kind::Command, now));
}

} // namespace haylen::ui
