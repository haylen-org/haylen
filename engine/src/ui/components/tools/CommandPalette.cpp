#include "ui/components/tools/CommandPalette.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/ListRow.hpp"
#include "ui/tools/FuzzyMatch.hpp"

namespace haylen::ui {

void CommandPalette::describe(KindBuilder<CommandPalette>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("CommandPalette");
    builder.event<Ran>();
    builder.event<Dismissed>();
    builder.custom<&CommandPalette::readCommands, &CommandPalette::writeCommands>("commands", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&CommandPalette::query>("query", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = inspected, .player = true});
    builder.custom<&CommandPalette::readRecent, &CommandPalette::writeRecent>("recent", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .player = true});
    builder.property<&CommandPalette::recentLimit>("recentLimit", {.invalidation = Invalidation::kPaint, .minimum = 0, .maximum = kMaxRecent, .flags = inspected});
    builder.property<&CommandPalette::placeholder>("placeholder", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility});
}

// The recent commands keep within their limit, and a change of the commands, the query or the recent commands ranks the list again.
void CommandPalette::completeProperties(const PropertyReader& reader) {
    const auto limit = static_cast<std::size_t>(recentLimit);
    if (recent.size() > limit) {
        recent.resize(limit);
    }

    if (reader.has("commands") || reader.has("query") || reader.has("recent") || reader.has("recentLimit")) {
        stale = true;
    }
}

void CommandPalette::readCommands(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    if (value->size() > kMaxCommands) {
        reader.fail(name, "holds more than " + std::to_string(kMaxCommands) + " commands");
    }

    std::vector<Command> parsed;
    std::map<std::string, std::size_t, std::less<>> found;
    for (const core::Json& entry : *value) {
        if (!entry.is_object() || !entry.contains("id") || !entry.at("id").is_string() || entry.at("id").get_ref<const std::string&>().empty()) {
            reader.fail(name, "must hold objects with a non-empty string id");
        }

        core::JsonValidator::requireKnownKeys(entry, {"id", "text", "shortcut", "group", "enabled"}, "\"commandPalette.commands\"");
        Command command{.id = entry.at("id").get<std::string>(), .text = {}, .group = {}, .shortcut = {}, .enabled = true};
        if (!found.emplace(command.id, parsed.size()).second) {
            reader.fail(name, "uses the command id \"" + command.id + "\" more than once");
        }

        const auto text = entry.find("text");
        if (text == entry.end()) {
            reader.fail(name, "gives the command \"" + command.id + "\" no text");
        }

        command.text = TextValue::fromJson(*text, reader.getQualifiedName(name));
        if (const auto group = entry.find("group"); group != entry.end()) {
            command.group = TextValue::fromJson(*group, reader.getQualifiedName(name));
        }

        if (const auto shortcut = entry.find("shortcut"); shortcut != entry.end()) {
            if (!shortcut->is_string()) {
                reader.fail(name, "gives the command \"" + command.id + "\" a shortcut that is not a string");
            }

            command.shortcut = shortcut->get<std::string>();
        }

        if (const auto enabled = entry.find("enabled"); enabled != entry.end()) {
            if (!enabled->is_boolean()) {
                reader.fail(name, "gives the command \"" + command.id + "\" an \"enabled\" that is not a boolean");
            }

            command.enabled = enabled->get<bool>();
        }

        parsed.push_back(std::move(command));
    }

    // The list shows nothing until it ranks the new commands, so nothing reads the places of the commands before.
    commands = std::move(parsed);
    places = std::move(found);
    shown.clear();
    highlighted = 0;
}

core::Json CommandPalette::writeCommands(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Command& command : commands) {
        list.push_back({{"id", command.id}, {"text", PropertyWriter::toJson(command.text)}, {"group", PropertyWriter::toJson(command.group)}, {"shortcut", command.shortcut}, {"enabled", command.enabled}});
    }

    return list;
}

void CommandPalette::readRecent(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list of command ids");
    }

    if (value->size() > static_cast<std::size_t>(kMaxRecent)) {
        reader.fail(name, "holds more than " + std::to_string(kMaxRecent) + " command ids");
    }

    std::vector<std::string> parsed;
    for (const core::Json& entry : *value) {
        if (!entry.is_string() || entry.get_ref<const std::string&>().empty()) {
            reader.fail(name, "must be a list of command ids");
        }

        parsed.push_back(entry.get<std::string>());
    }

    recent = std::move(parsed);
}

core::Json CommandPalette::writeRecent(std::string_view) const {
    return recent;
}

// A palette fills the width it gets, and its height holds the field and a row for each command up to eight, so typing never changes its size.
math::Vec2 CommandPalette::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    const auto rows = static_cast<float>(std::clamp<std::size_t>(commands.size(), 1, kShownRows));
    const float top = context.getMetric(Theme::Metric::ControlHeight) + context.getLength(Theme::Length::SpaceSmall);
    return {availableWidth < Constraints::kUnbounded ? availableWidth : 480.0F, top + context.getMetric(Theme::Metric::ListRowHeight) * rows};
}

math::Rect2D CommandPalette::getField(Context& context, const math::Rect2D& bounds) {
    return {bounds.x, bounds.y, bounds.width, std::min(bounds.height, context.getMetric(Theme::Metric::ControlHeight))};
}

math::Rect2D CommandPalette::getList(Context& context, const math::Rect2D& bounds) {
    const float top = context.getMetric(Theme::Metric::ControlHeight) + context.getLength(Theme::Length::SpaceSmall);
    return {bounds.x, bounds.y + top, bounds.width, std::max(0.0F, bounds.height - top)};
}

// The rows move up by the offset of the scroll.
math::Rect2D CommandPalette::getRow(Context& context, const math::Rect2D& list, std::size_t place) const {
    const float row = context.getMetric(Theme::Metric::ListRowHeight);
    const float top = list.y + row * static_cast<float>(place) - static_cast<float>(scroll.getOffset());
    return {list.x, top, list.width, row};
}

// The press of a row runs its command, and the rows scroll under a finger while they are taller than the list.
GestureInterest CommandPalette::getGestureInterest(const PointerEvent& down) const {
    const bool scrolls = drawnList.contains(down.position) && scroll.getMaximum() > 0.0;
    return {.tap = true, .scrollsVertically = scrolls, .gliding = scroll.isGliding()};
}

void CommandPalette::render(Context& context, const math::Rect2D& bounds) {
    const math::Rect2D list = getList(context, bounds);
    drawnList = list;

    const EditableText::Result typed = drawField(context, getField(context, bounds));
    if (!query.empty() && context.getLanguage() != rankedLanguage) {
        stale = true;
    }

    if (stale) {
        rank(context);
    }

    followKeys(context);
    if (typed.submitted && !shown.empty()) {
        run(context, highlighted);
    }

    if (typed.cancelled) {
        context.emit(*this, Dismissed{});
    }

    if (stale) {
        rank(context);
    }

    followScroll(context, list);
    if (revealing) {
        reveal(context, list);
    }

    drawRows(context, list);

    const auto offset = static_cast<float>(scroll.getOffset());
    if (offset != paintedOffset) {
        paintedOffset = offset;
        invalidatePaint();
        invalidateHighlight();
    }
}

// The field takes the keyboard when the palette takes the focus, and every character the person types ranks the list again.
EditableText::Result CommandPalette::drawField(Context& context, const math::Rect2D& field) {
    const platform::TextInput::Options input{.keyboard = platform::TextInput::Keyboard::Search, .returnKey = platform::TextInput::ReturnKey::Go, .capitalization = platform::TextInput::Capitalization::None};
    const std::string_view hint = context.getText(placeholder);
    const EditableText::Options options{.placeholder = hint, .input = input, .focus = takeFocusRequest()};
    const math::Vec2 offset = getBounds().getMin() - getLayoutBounds().getMin();
    const EditableText::Result typed = editor.update(context, field, offset, query, options);
    context.getAccessibility().addValuePart(context, typed.item, field, platform::AccessibilityElement::Role::TextField, hint, query, platform::AccessibilityElement::Activate);

    if (typed.fieldChanged) {
        invalidatePaint();
    }

    if (typed.selectionChanged) {
        recordSelection(context);
    }

    if (typed.caretChanged) {
        recordCaret(context);
    }

    if (typed.changed) {
        stale = true;
        context.playSound(Theme::Sound::Type);
    }

    return typed;
}

// The steps that the up and down keys and actions took while the field edited move the highlight, and while the field has the focus without editing, the focus hands the palette up and down.
void CommandPalette::followKeys(Context& context) {
    for (; steps < 0; ++steps) {
        move(context, -1);
    }

    for (; steps > 0; --steps) {
        move(context, 1);
    }

    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        move(context, *direction == FocusDirection::Up ? -1 : 1);
    }
}

// An empty query shows the recent commands first, the newest at the top, and then the others in their order. A query shows the commands whose text holds its characters in order, the best match first, and keeps the order of the commands between matches of one score.
void CommandPalette::rank(Context& context) {
    stale = false;
    rankedLanguage.assign(context.getLanguage());
    shown.clear();
    scores.assign(commands.size(), 0);

    if (query.empty()) {
        // The score marks the recent commands that the list shows already, which the rest of the list leaves out.
        for (const std::string& id : recent) {
            const auto found = places.find(id);
            if (found != places.end() && scores[found->second] == 0) {
                scores[found->second] = 1;
                shown.push_back(found->second);
            }
        }

        for (std::size_t index = 0; index < commands.size(); ++index) {
            if (scores[index] == 0) {
                shown.push_back(index);
            }
        }
    } else {
        for (std::size_t index = 0; index < commands.size(); ++index) {
            if (const std::optional<int> score = FuzzyMatch::score(query, context.getText(commands[index].text))) {
                scores[index] = *score;
                shown.push_back(index);
            }
        }

        std::ranges::sort(shown, [this](std::size_t left, std::size_t right) { return scores[left] != scores[right] ? scores[left] > scores[right] : left < right; });
    }

    highlighted = 0;
    scroll.jumpTo(0.0);
    invalidatePaint();
    invalidateHighlight();
}

void CommandPalette::move(Context& context, int by) {
    if (shown.empty()) {
        return;
    }

    std::size_t next = highlighted;
    if (by < 0 && highlighted > 0) {
        next = highlighted - 1;
    } else if (by > 0 && highlighted + 1 < shown.size()) {
        next = highlighted + 1;
    }

    if (next == highlighted) {
        return;
    }

    highlighted = next;
    revealing = true;
    context.playSound(Theme::Sound::Step);
    invalidateHighlight();
}

// The rows scroll the least that shows the highlighted row whole.
void CommandPalette::reveal(Context& context, const math::Rect2D& list) {
    revealing = false;
    const auto row = static_cast<double>(context.getMetric(Theme::Metric::ListRowHeight));
    const double top = row * static_cast<double>(highlighted);
    const double shift = Scroller::getNearestShift(top - scroll.getOffset(), row, list.height);
    if (shift != 0.0) {
        scroll.animateTo(scroll.getOffset() + shift);
        context.requestFrame();
    }
}

// The rows move on the pixels of a trackpad and the lines of a wheel, and follow a finger past the slop, with the physics of the platform or of the theme past their ends.
void CommandPalette::followScroll(Context& context, const math::Rect2D& list) {
    scroll.setPhysics(context.getScrollPhysics(std::nullopt, true), context.getScrollPhysics(std::nullopt, false), false, true);
    const auto row = static_cast<double>(context.getMetric(Theme::Metric::ListRowHeight));
    const double content = row * static_cast<double>(shown.size());
    scroll.setRange(std::max(0.0, content - static_cast<double>(list.height)), list.height);

    const ImGuiID id = ImGui::GetID("##rows");
    const bool underPointer = getPointerState().isOver();
    const Context::WheelScroll wheel = context.takeWheel(id, list, false, scroll.getOffset(), scroll.getMaximum(), underPointer);
    scroll.follow(wheel, -1.0, context.getDeltaSeconds());
    finger.follow(context, scroll, id, list, false, underPointer);
    scroll.update(context.getDeltaSeconds());
    if (scroll.isMoving()) {
        context.requestFrame();
    }
}

// Only the rows that show in the list draw, each an item that a press runs, which screen readers read as the buttons of a list.
void CommandPalette::drawRows(Context& context, const math::Rect2D& list) {
    AccessibilityTree& accessibility = context.getAccessibility();
    const bool described = accessibility.isEnabled();
    if (described) {
        accessibility.beginGroup(context, ImGui::GetID("##list"), list, platform::AccessibilityElement::Role::List, {});
    }

    const float radius = context.getMetric(Theme::Metric::ControlRadius) * 0.5F;
    std::optional<std::size_t> lit;
    InteractionState shownState;
    std::optional<std::size_t> pressed;
    for (std::size_t place = 0; place < shown.size(); ++place) {
        const math::Rect2D row = getRow(context, list, place);
        if (row.y >= list.getBottom()) {
            break;
        }

        if (row.getBottom() <= list.y) {
            continue;
        }

        const Command& command = commands[shown[place]];
        const math::Rect2D area = row.intersection(list);
        ImGui::PushID(command.id.data(), command.id.data() + command.id.size());
        const Widgets::Interaction state = Widgets::interact(context, area, radius, "##row", ImGuiButtonFlags_NoNavFocus);
        ImGui::PopID();

        if (command.enabled && !state.state.isEmpty()) {
            lit = place;
            shownState = state.state;
        }

        bool spokenPress = false;
        if (described) {
            spoken.clear();
            AccessibilityTree::appendParts(spoken, {context.getText(command.text), context.getText(command.group), command.shortcut});
            if (command.enabled) {
                accessibility.addButton(context, state.id, area, spoken);
                spokenPress = accessibility.takePress(state.id);
            } else {
                accessibility.addElement(context, state.id, area, platform::AccessibilityElement::Role::Text, spoken);
            }
        }

        if (state.clicked || spokenPress) {
            pressed = place;
        }
    }

    if (described) {
        accessibility.endGroup();
    }

    if (lit != litRow || shownState != litState) {
        litRow = lit;
        litState = shownState;
        invalidateHighlight();
    }

    if (pressed) {
        run(context, *pressed);
    }
}

// Running a command moves it to the front of the recent commands within their limit, and the list ranks again, so with an empty query the command shows first.
void CommandPalette::run(Context& context, std::size_t place) {
    const Command& command = commands[shown[place]];
    if (!command.enabled) {
        return;
    }

    std::erase(recent, command.id);
    recent.insert(recent.begin(), command.id);
    recent.resize(std::min(recent.size(), static_cast<std::size_t>(recentLimit)));
    stale = true;
    context.playSound(Theme::Sound::Press);
    context.emit(*this, Ran{.command = command.id});
}

// While the field edits, the up and down keys and the directions of a gamepad move the highlight, since a field of one line takes neither, and every other key goes to the field.
bool CommandPalette::handleKey(InputContext&, const KeyEvent& event) {
    if (!editor.isEditing() || (event.key != input::Key::Up && event.key != input::Key::Down)) {
        return editor.handleKey(event);
    }

    if (event.down) {
        steps += event.key == input::Key::Up ? -1 : 1;
    }

    return true;
}

bool CommandPalette::handleText(InputContext&, const TextEvent& event) {
    return editor.handleText(event);
}

bool CommandPalette::handleAction(InputContext&, const ActionEvent& event) {
    const bool vertical = event.action == NavigationInput::Action::Up || event.action == NavigationInput::Action::Down;
    if (!editor.isEditing() || !vertical) {
        return editor.handleAction(event);
    }

    if (event.down && !event.cancelled) {
        steps += event.action == NavigationInput::Action::Up ? -1 : 1;
    }

    return true;
}

// Screen readers read the palette as a group named by its placeholder, which holds its field and the list of its rows.
bool CommandPalette::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Group;
    element.label.assign(context.getText(placeholder));
    return true;
}

// The field paints with its text, the highlight of the rows paints under their text, and the rows clip to the list and fade along the edges past which it continues.
void CommandPalette::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D list = getList(context, paintContext.getContent());
    editor.paint(painter, context);
    recordSelection(context);
    recordCaret(context);

    const double offset = scroll.getOffset();
    const std::optional<graphics2d::Renderer2D::Fade> fade = ScrollFade::getEdges(context, list, false, offset, scroll.getMaximum() - offset);
    painter.pushClip(list);
    if (fade) {
        painter.pushFade(list, *fade);
    }

    painter.drawLayer(PaintLayer::Highlight);
    for (std::size_t place = 0; place < shown.size(); ++place) {
        const math::Rect2D row = getRow(context, list, place);
        if (row.y >= list.getBottom()) {
            break;
        }

        if (row.getBottom() > list.y) {
            paintRow(painter, context, row, commands[shown[place]]);
        }
    }

    if (fade) {
        painter.popFade();
    }

    painter.popClip();
}

// The highlighted row takes the color of the selection, and the row under the pointer or held takes the color of its state.
void CommandPalette::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D list = getList(context, paintContext.getContent());
    const std::array<float, 4> radii = ListRow::getRadii(context, list, context.getMetric(Theme::Metric::ControlRadius) * 0.5F);
    painter.pushClip(list);
    if (litRow && *litRow < shown.size() && *litRow != highlighted) {
        ListRow::paintHighlight(painter, context, getRow(context, list, *litRow), litState, false, radii);
    }

    if (highlighted < shown.size()) {
        ListRow::paintHighlight(painter, context, getRow(context, list, highlighted), {}, true, radii);
    }

    painter.popClip();
}

// A row shows the text of its command on the side where the UI starts, dimmed while the command is disabled, and its group and its shortcut dimmed toward the end.
void CommandPalette::paintRow(Painter& painter, Context& context, const math::Rect2D& row, const Command& command) {
    const float padding = context.getMetric(Theme::Metric::RowPadding);
    const float gap = context.getLength(Theme::Length::SpaceMedium);
    const math::Color muted = context.getColor(Theme::Color::TextMuted);
    const std::string_view group = context.getText(command.group);
    const float shortcutWidth = command.shortcut.empty() ? 0.0F : Typography::measure(context, Theme::Font::Caption, command.shortcut).x;
    const float groupWidth = group.empty() ? 0.0F : Typography::measure(context, Theme::Font::Caption, group).x;

    const float end = row.getRight() - padding;
    const float groupEnd = shortcutWidth > 0.0F ? end - shortcutWidth - gap : end;
    const float textEnd = groupWidth > 0.0F ? groupEnd - groupWidth - gap : groupEnd;
    const math::Rect2D text = context.mirror(math::Rect2D::fromMinMax({row.x + padding, row.y}, {std::max(row.x + padding, textEnd), row.getBottom()}), row);
    painter.pushClip(text);
    Typography::drawAligned(painter, context, Theme::Font::Body, text, context.getColor(command.enabled ? Theme::Color::Text : Theme::Color::TextDisabled), context.getText(command.text), Alignment::Start);
    painter.popClip();

    if (groupWidth > 0.0F) {
        const math::Rect2D caption = context.mirror({groupEnd - groupWidth, row.y, groupWidth, row.height}, row);
        Typography::drawAligned(painter, context, Theme::Font::Caption, caption, muted, group, Alignment::Start);
    }

    if (shortcutWidth > 0.0F) {
        const math::Rect2D keys = context.mirror({end - shortcutWidth, row.y, shortcutWidth, row.height}, row);
        Typography::drawAligned(painter, context, Theme::Font::Caption, keys, muted, command.shortcut, Alignment::Start);
    }
}

void CommandPalette::recordSelection(Context& context) {
    Painter painter(beginLayer(PaintLayer::Selection));
    editor.paintSelection(painter, context);
}

void CommandPalette::recordCaret(Context& context) {
    Painter painter(beginLayer(PaintLayer::Caret));
    editor.paintCaret(painter, context);
}

} // namespace haylen::ui
