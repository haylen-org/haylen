#include "ui/components/inputs/TimePicker.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/localization/FormatterRules.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

using Element = platform::AccessibilityElement;

void TimePicker::describe(KindBuilder<TimePicker>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("TimePicker").parts({"field", "popup"}).event<Changed>().event<Opened>().event<Closed>();
    builder.property<&TimePicker::value>("value", {.invalidation = measured, .flags = inspected, .player = true});
    builder.property<&TimePicker::placeholder>("placeholder", {.invalidation = measured});
    builder.property<&TimePicker::minuteStep>("minuteStep", {.invalidation = Invalidation::kPaint, .minimum = 1, .maximum = 30, .flags = inspected});
}

// The minutes of the grid fill every hour evenly, so the step divides an hour.
void TimePicker::completeProperties(const PropertyReader& reader) {
    if (60 % minuteStep != 0) {
        reader.fail("minuteStep", "must divide 60, such as 5, 10 or 15");
    }

    time = parse(reader, value);
}

std::optional<int> TimePicker::parse(const PropertyReader& reader, std::string_view text) {
    if (text.empty()) {
        return std::nullopt;
    }

    int hour = -1;
    int minute = -1;
    const bool shaped = text.size() == 5 && text[2] == ':';
    const char* start = text.data();
    const bool numbers = shaped && std::from_chars(start, start + 2, hour).ptr == start + 2 && std::from_chars(start + 3, start + 5, minute).ptr == start + 5;
    if (!numbers || hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        reader.fail("value", "must be a time from \"00:00\" to \"23:59\" written as \"HH:MM\", such as \"09:30\", or empty");
    }

    return hour * 60 + minute;
}

void TimePicker::followLanguage(Context& context) {
    const std::string_view language = localization::FormatterRules::resolveLanguage(context.getLanguage());
    if (clockLanguage == language) {
        return;
    }

    clockLanguage = language;
    const localization::FormatterClient& formatter = context.getFormatter();
    twelveHours = formatter.getCalendar(language).hourCycle == localization::FormatterClient::HourCycle::H12;
    periodNames[0] = formatter.getDayPeriodName(language, localization::FormatterClient::DayPeriod::Am);
    periodNames[1] = formatter.getDayPeriodName(language, localization::FormatterClient::DayPeriod::Pm);
    invalidateLayout();
}

int TimePicker::getChosenMinutes() const noexcept {
    return time.value_or(0);
}

// The grids are six cells wide, a little wider than a control is tall: the hours in two or four rows, the periods in one row of two halves for a clock of twelve hours, and the minutes in as many rows as the step needs, each a gap apart.
math::Vec2 TimePicker::measureGrids(Context& context) const {
    const float cell = context.getMetric(Theme::Metric::ControlHeight);
    const float gap = context.getMetric(Theme::Metric::ItemSpacing);
    const int hourRows = (twelveHours ? 12 : 24) / kColumns;
    const int minuteCount = 60 / minuteStep;
    const int minuteRows = (minuteCount + kColumns - 1) / kColumns;
    const int rows = hourRows + minuteRows + (twelveHours ? 1 : 0);
    const float gaps = gap * (twelveHours ? 2.0F : 1.0F);
    return {cell * 1.25F * static_cast<float>(kColumns), cell * static_cast<float>(rows) + gaps};
}

// Each hour keeps the minutes of the chosen time and each minute its hour, so a press changes one of them, and the periods keep the hour on the clock and move it across noon.
void TimePicker::placeCells(Context& context, const math::Rect2D& box) {
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    const float width = box.width / static_cast<float>(kColumns);
    const float gap = context.getMetric(Theme::Metric::ItemSpacing);
    const int chosen = getChosenMinutes();
    const int minutePart = chosen % 60;
    const int hourPart = chosen / 60;
    const bool afternoon = chosen >= kMinutesPerDay / 2;
    cells.clear();

    float top = box.y;
    const int hours = twelveHours ? 12 : 24;
    for (int slot = 0; slot < hours; ++slot) {
        const int hour = twelveHours ? slot + (afternoon ? 12 : 0) : slot;
        const math::Rect2D area{box.x + width * static_cast<float>(slot % kColumns), top + height * static_cast<float>(slot / kColumns), width, height};
        cells.push_back({.minutes = hour * 60 + minutePart, .period = false, .minute = false, .area = context.mirror(area, box)});
    }

    top += height * static_cast<float>(hours / kColumns) + gap;
    if (twelveHours) {
        const int morning = chosen % (kMinutesPerDay / 2);
        for (int half = 0; half < 2; ++half) {
            const math::Rect2D area{box.x + box.width * 0.5F * static_cast<float>(half), top, box.width * 0.5F, height};
            cells.push_back({.minutes = morning + half * kMinutesPerDay / 2, .period = true, .minute = false, .area = context.mirror(area, box)});
        }

        top += height + gap;
    }

    const int minuteCount = 60 / minuteStep;
    for (int slot = 0; slot < minuteCount; ++slot) {
        const math::Rect2D area{box.x + width * static_cast<float>(slot % kColumns), top + height * static_cast<float>(slot / kColumns), width, height};
        cells.push_back({.minutes = hourPart * 60 + slot * minuteStep, .period = false, .minute = true, .area = context.mirror(area, box)});
    }
}

bool TimePicker::isChosen(const Cell& cell) const noexcept {
    if (!time) {
        return false;
    }

    if (cell.period) {
        return (*time >= kMinutesPerDay / 2) == (cell.minutes >= kMinutesPerDay / 2);
    }

    return cell.minute ? *time % 60 == cell.minutes % 60 : *time / 60 == cell.minutes / 60;
}

// An hour shows as the clock of the language counts it, from 12 to 11 or from 00 to 23, a minute with two digits and a period by its name.
void TimePicker::writeCell(std::string& out, const Cell& cell) const {
    if (cell.period) {
        out.append(periodNames[cell.minutes >= kMinutesPerDay / 2 ? 1 : 0]);
        return;
    }

    if (cell.minute) {
        const int minute = cell.minutes % 60;
        out.push_back(static_cast<char>('0' + minute / 10));
        out.push_back(static_cast<char>('0' + minute % 10));
        return;
    }

    const int hour = cell.minutes / 60;
    if (twelveHours) {
        Typography::appendNumber(out, static_cast<double>(hour % 12 == 0 ? 12 : hour % 12), 0);
        return;
    }

    out.push_back(static_cast<char>('0' + hour / 10));
    out.push_back(static_cast<char>('0' + hour % 10));
}

void TimePicker::followText(Context& context) {
    const std::string_view language = localization::FormatterRules::resolveLanguage(context.getLanguage());
    if (textTime == time && textLanguage == language) {
        return;
    }

    textTime = time;
    textLanguage = language;
    shownText = time ? std::string(context.getFormatter().formatDate(language, static_cast<std::int64_t>(*time) * 60, kTimeOptions)) : std::string();
    invalidateLayout();
    invalidatePaint();
}

float TimePicker::measureLeastWidth(Context& context) {
    followLanguage(context);
    followText(context);
    const float placeholderWidth = Typography::measure(context, Theme::Font::Body, context.getText(placeholder)).x;
    const float textWidth = Typography::measure(context, Theme::Font::Body, shownText).x;
    return PopupField::measure(context, std::max(placeholderWidth, textWidth)).size.x;
}

math::Vec2 TimePicker::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const PopupField::Measure measured = PopupField::measure(context, 0.0F);
    reportBaseline(measured.baseline);
    return {measureLeastWidth(context), measured.size.y};
}

void TimePicker::render(Context& context, const math::Rect2D&) {
    followLanguage(context);
    const math::Rect2D& box = getBounds();
    const Widgets::Interaction state = Widgets::interact(context, box, context.getMetric(Theme::Metric::ControlRadius), "##time");
    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (field.follow(context, popup)) {
        invalidateHighlight();
    }

    if (state.clicked) {
        PopupField::open(context, popup);
    }

    // A press on an hour or a period changes the time and keeps the grids open for the minutes, and a press on a minute closes them.
    if (const std::optional<Cell> picked = drawGrids(context); picked && picked->minutes != time) {
        time = picked->minutes;
        value.clear();
        value.push_back(static_cast<char>('0' + *time / 600));
        value.push_back(static_cast<char>('0' + *time / 60 % 10));
        value.push_back(':');
        value.push_back(static_cast<char>('0' + *time % 60 / 10));
        value.push_back(static_cast<char>('0' + *time % 10));
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.value = value});
    }

    followText(context);
}

// Each cell is a button that screen readers read by the time it picks, such as "9:30 AM", or by its period, and the focus starts on the chosen hour or on the first one.
std::optional<TimePicker::Cell> TimePicker::drawGrids(Context& context) {
    if (!popup.isShowing(context)) {
        return std::nullopt;
    }

    const float padding = context.getMetric(Theme::Metric::PanelPadding);
    const math::Vec2 size = measureGrids(context);
    const std::optional<math::Rect2D> box = popup.begin(context, padding, size, getBounds(), size.x + padding * 2.0F);
    if (!box) {
        return std::nullopt;
    }

    context.blockPointer(popup.getFrame());
    placeCells(context, *box);
    const std::string_view language = localization::FormatterRules::resolveLanguage(context.getLanguage());
    if (namedTime != time || namesLanguage != language || namedStep != minuteStep || cellNames.size() != cells.size()) {
        namedTime = time;
        namesLanguage = language;
        namedStep = minuteStep;
        cellNames.resize(cells.size());
        for (std::size_t index = 0; index < cells.size(); ++index) {
            const Cell& cell = cells[index];
            const auto seconds = static_cast<std::int64_t>(cell.minutes) * 60;
            cellNames[index] = cell.period ? periodNames[cell.minutes >= kMinutesPerDay / 2 ? 1 : 0] : std::string(context.getFormatter().formatDate(language, seconds, kTimeOptions));
        }
    }

    AccessibilityTree& tree = context.getAccessibility();
    const bool appearing = popup.isAppearing();
    std::optional<std::size_t> focused;
    for (std::size_t index = 0; index < cells.size() && !focused; ++index) {
        if (!cells[index].period && !cells[index].minute && isChosen(cells[index])) {
            focused = index;
        }
    }

    cellItems.resize(cells.size());
    cellStates.resize(cells.size());
    std::optional<Cell> picked;
    for (std::size_t index = 0; index < cells.size(); ++index) {
        const Cell& cell = cells[index];
        context.pushId(static_cast<int>(index));
        const Widgets::Interaction state = Widgets::interact(context, cell.area, context.getMetric(Theme::Metric::ControlRadius), "##cell");
        context.popId();
        cellItems[index] = state.id;
        cellStates[index] = state.state;
        tree.addPart(context, state.id, cell.area, Element::Role::Button, cellNames[index], isChosen(cell) ? Element::Selected : 0);
        if (appearing && index == focused.value_or(0)) {
            Widgets::focusItem(context, state.id, state.bounds);
        }

        if (state.clicked) {
            picked = cell;
        }
    }

    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    paintGrids(painter, context);
    context.play(list);

    if (picked && picked->minute) {
        popup.close(context);
    }

    popup.end(context);
    return picked;
}

// The chosen hour, period and minute fill their cells with the accent, and a cell under the pointer or a press fills it with the color of the hover or the press.
void TimePicker::paintGrids(Painter& painter, Context& context) const {
    const float radius = context.getMetric(Theme::Metric::ControlRadius);
    for (std::size_t index = 0; index < cells.size(); ++index) {
        const Cell& cell = cells[index];
        const InteractionState& state = cellStates[index];
        const math::Rect2D fill = cell.area.expanded(-context.getLength(Theme::Length::SpaceExtraSmall));
        const bool chosen = isChosen(cell);
        if (chosen) {
            painter.drawShape({.bounds = fill, .radii = {radius, radius, radius, radius}, .color = context.getColor(Theme::Color::Accent)});
        } else if (state.has(InteractionState::State::Pressed) || state.has(InteractionState::State::Hovered)) {
            const Theme::Color shade = state.has(InteractionState::State::Pressed) ? Theme::Color::Pressed : Theme::Color::Hover;
            painter.drawShape({.bounds = fill, .radii = {radius, radius, radius, radius}, .color = context.getColor(shade)});
        }

        std::string& text = context.getFrameText();
        writeCell(text, cell);
        Typography::drawAligned(painter, context, Theme::Font::Body, cell.area, context.getColor(chosen ? Theme::Color::OnAccent : Theme::Color::Text), text, Alignment::Center);
        paintRing(painter, context, fill, cellItems[index]);
    }
}

// The rings of the focus paint over the grids, since the layers of the field lie under its popup.
void TimePicker::paintRing(Painter& painter, Context& context, const math::Rect2D& area, ItemStack::Id item) const {
    if (!context.getFocus().isRingShown(item)) {
        return;
    }

    const graphics2d::Box2D::Outline& outline = getPartStyle("focusRing").box.outline;
    Widgets::paintFocusRing(painter, context, area.expanded(outline.offset + outline.width), context.getMetric(Theme::Metric::ControlRadius), false, outline);
}

void TimePicker::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const bool empty = !time;
    PopupField::paint(painter, context, paintContext.getContent(), empty ? context.getText(placeholder) : std::string_view(shownText), empty);
}

void TimePicker::paintHighlight(PaintContext& paintContext, Painter& painter) {
    field.paintHighlight(painter, paintContext.getContext(), paintContext.getBounds(), getInteraction().has(InteractionState::State::Hovered));
}

// Screen readers read the field as a box of choices whose value is the time as the field shows it.
bool TimePicker::describeAccessibility(Context& context, Element& element) const {
    element.role = Element::Role::ComboBox;
    element.value.assign(time ? std::string_view(shownText) : context.getText(placeholder));
    element.actions = Element::Activate;
    return true;
}

void TimePicker::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Component::writeDefaultStyle(context, style);
    Popup::writeDefaultStyle(context, style);
}

} // namespace haylen::ui
