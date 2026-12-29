#include "ui/components/inputs/DatePicker.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <format>
#include <string_view>
#include <utility>

#include "haylen/localization/Calendar.hpp"
#include "haylen/localization/FormatterRules.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

using Element = platform::AccessibilityElement;

void DatePicker::describe(KindBuilder<DatePicker>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("DatePicker").parts({"field", "popup"}).event<Changed>().event<Opened>().event<Closed>();
    builder.property<&DatePicker::value>("value", {.invalidation = measured, .flags = inspected, .player = true});
    builder.property<&DatePicker::minimum>("minimum", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&DatePicker::maximum>("maximum", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&DatePicker::placeholder>("placeholder", {.invalidation = measured});
    builder.choice<&DatePicker::dateStyle>("dateStyle", {.invalidation = measured, .flags = inspected});
}

// The date and the ends of the range read again together, so an end never passes the other.
void DatePicker::completeProperties(const PropertyReader& reader) {
    date = parse(reader, "value", value);
    lowest = parse(reader, "minimum", minimum);
    highest = parse(reader, "maximum", maximum);
    if (lowest && highest && *lowest > *highest) {
        reader.fail(reader.has("maximum") ? "maximum" : "minimum", "must leave \"maximum\" on or after \"minimum\"");
    }
}

std::optional<DatePicker::Date> DatePicker::parse(const PropertyReader& reader, std::string_view name, std::string_view text) {
    if (text.empty()) {
        return std::nullopt;
    }

    Date read;
    const char* start = text.data();
    const bool shaped = text.size() == 10 && text[4] == '-' && text[7] == '-';
    const bool numbers = shaped && std::from_chars(start, start + 4, read.year).ptr == start + 4 && std::from_chars(start + 5, start + 7, read.month).ptr == start + 7 && std::from_chars(start + 8, start + 10, read.day).ptr == start + 10;
    const bool valid = numbers && read.year >= 1 && read.month >= 1 && read.month <= 12 && read.day >= 1 && read.day <= localization::Calendar::getDaysInMonth(read.year, read.month);
    if (!valid) {
        reader.fail(name, "must be a date from \"0001-01-01\" to \"9999-12-31\" written as \"YYYY-MM-DD\", such as \"2026-12-21\", or empty");
    }

    return read;
}

void DatePicker::write(std::string& out, const Date& written) {
    out = std::format("{:04}-{:02}-{:02}", written.year, written.month, written.day);
}

// The seconds from 1970 to the start of the day in UTC, by the algorithm of the proleptic Gregorian calendar that the C++ library uses for its own dates.
std::int64_t DatePicker::toSeconds(const Date& from) noexcept {
    const std::int64_t year = from.year - (from.month <= 2 ? 1 : 0);
    const std::int64_t era = (year >= 0 ? year : year - 399) / 400;
    const std::int64_t yearOfEra = year - era * 400;
    const std::int64_t dayOfYear = (153 * (from.month > 2 ? from.month - 3 : from.month + 9) + 2) / 5 + from.day - 1;
    const std::int64_t dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
    return (era * 146097 + dayOfEra - 719468) * kSecondsPerDay;
}

DatePicker::Date DatePicker::getToday() {
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const localization::Calendar::Fields fields = localization::Calendar::toLocalFields(now.time_since_epoch().count());
    return {.year = fields.year, .month = fields.month, .day = fields.day};
}

DatePicker::Date DatePicker::getOpeningMonth() const {
    Date shown = date.value_or(today);
    if (lowest && shown < *lowest) {
        shown = *lowest;
    }

    if (highest && shown > *highest) {
        shown = *highest;
    }

    return {.year = shown.year, .month = shown.month, .day = 1};
}

bool DatePicker::isPickable(const Date& day) const noexcept {
    return (!lowest || day >= *lowest) && (!highest || day <= *highest);
}

// A month shows when one of its days lies inside the range and inside the years that the field writes.
bool DatePicker::isMonthShown(const Date& month) const noexcept {
    if (month.year < 1 || month.year > kMaxYear) {
        return false;
    }

    const Date last{.year = month.year, .month = month.month, .day = localization::Calendar::getDaysInMonth(month.year, month.month)};
    return (!lowest || last >= *lowest) && (!highest || month <= *highest);
}

DatePicker::Date DatePicker::getMonth(int step) const noexcept {
    const int months = shownMonth.month - 1 + step;
    const std::int64_t years = months < 0 ? -1 : months / 12;
    return {.year = shownMonth.year + years, .month = (months % 12 + 12) % 12 + 1, .day = 1};
}

// The buttons step while a day lies that way that the range and the years of the field hold.
bool DatePicker::isStepShown(int step) const noexcept {
    if (!firstYear) {
        return isMonthShown(getMonth(step));
    }

    const std::int64_t first = *firstYear + step * kYears;
    const std::int64_t last = first + kYears - 1;
    return last >= 1 && first <= kMaxYear && (!lowest || last >= lowest->year) && (!highest || first <= highest->year);
}

// The calendar is seven cells wide, each as tall as a control, with a row of the title and its buttons over a row of the names of the days and six weeks of days.
math::Vec2 DatePicker::measureCalendar(Context& context) const {
    const float cell = context.getMetric(Theme::Metric::ControlHeight);
    const float names = Typography::getLineHeight(context, Theme::Font::Caption) + context.getLength(Theme::Length::SpaceSmall);
    return {cell * static_cast<float>(kWeekDays), cell * static_cast<float>(kWeeks + 1) + names};
}

// The button of the month before stands on the side where the UI starts, and the days run from that side.
DatePicker::Places DatePicker::place(Context& context, const math::Rect2D& box) const {
    const float cell = context.getMetric(Theme::Metric::ControlHeight);
    const float names = Typography::getLineHeight(context, Theme::Font::Caption) + context.getLength(Theme::Length::SpaceSmall);
    Places places;
    places.cell = cell;
    places.previous = context.mirror({box.x, box.y, cell, cell}, box);
    places.next = context.mirror({box.getRight() - cell, box.y, cell, cell}, box);
    places.title = {box.x + cell, box.y, box.width - cell * 2.0F, cell};
    places.weekdays = {box.x, box.y + cell, box.width, names};
    places.days = {box.x, places.weekdays.getBottom(), box.width, cell * static_cast<float>(kWeeks)};
    return places;
}

math::Rect2D DatePicker::getDayRect(const Places& places, int slot) const noexcept {
    const float column = static_cast<float>(slot % kWeekDays);
    const float row = static_cast<float>(slot / kWeekDays);
    return {places.days.x + column * places.cell, places.days.y + row * places.cell, places.cell, places.cell};
}

math::Rect2D DatePicker::getYearRect(const Places& places, int slot) const noexcept {
    const float width = places.days.width / static_cast<float>(kYearColumns);
    const auto column = static_cast<float>(slot % kYearColumns);
    const auto row = static_cast<float>(slot / kYearColumns);
    return {places.days.x + column * width, places.days.y + row * places.cell, width, places.cell};
}

bool DatePicker::isYearShown(std::int64_t year) const noexcept {
    return year >= 1 && year <= kMaxYear && (!lowest || year >= lowest->year) && (!highest || year <= highest->year);
}

DatePicker::Date DatePicker::getMonthOfYear(std::int64_t year) const noexcept {
    Date month{.year = year, .month = shownMonth.month, .day = 1};
    if (lowest && month.year == lowest->year) {
        month.month = std::max(month.month, lowest->month);
    }

    if (highest && month.year == highest->year) {
        month.month = std::min(month.month, highest->month);
    }

    return month;
}

// The years stand in fixed groups, so a year always has the same neighbors.
void DatePicker::showYears(std::int64_t year) {
    firstYear = (year - 1) / kYears * kYears + 1;
    takesFocus = true;
}

// The day that takes the focus as the calendar opens, held inside the range, since a day outside it takes no focus.
int DatePicker::getFocusDay() const noexcept {
    Date day = shownMonth;
    if (date && date->year == shownMonth.year && date->month == shownMonth.month) {
        day = *date;
    } else if (today.year == shownMonth.year && today.month == shownMonth.month) {
        day = today;
    }

    if (lowest && day < *lowest) {
        return lowest->day;
    }

    return highest && day > *highest ? highest->day : day.day;
}

// The first week of the month starts on the first day of the language, so the days before the first of the month stay empty.
int DatePicker::getLeadingDays() const {
    const auto starts = static_cast<int>(localization::Calendar::getWeekday(shownMonth.year, shownMonth.month, 1));
    return (starts - firstDay + kWeekDays) % kWeekDays;
}

void DatePicker::followText(Context& context) {
    const std::string_view language = localization::FormatterRules::resolveLanguage(context.getLanguage());
    if (textDate == date && textLanguage == language && textStyle == dateStyle) {
        return;
    }

    textDate = date;
    textLanguage = language;
    textStyle = dateStyle;
    shownText = date ? std::string(context.getFormatter().formatDate(language, toSeconds(*date), {.parts = localization::FormatterClient::DateParts::Date, .date = dateStyle, .timeZone = localization::FormatterClient::TimeZone::Offset})) : std::string();
    invalidateLayout();
    invalidatePaint();
}

// Screen readers read each day by its full date, such as "Monday, December 21, 2026", and the calendar shows the name of its month and the short names of the days from the first day of the week, written once for each month that the calendar shows.
void DatePicker::nameMonth(Context& context) {
    const std::string_view language = localization::FormatterRules::resolveLanguage(context.getLanguage());
    if (namedMonth == shownMonth && namesLanguage == language) {
        return;
    }

    namedMonth = shownMonth;
    namesLanguage = language;
    const localization::FormatterClient& formatter = context.getFormatter();
    title = formatter.formatDate(language, toSeconds(shownMonth), {.parts = localization::FormatterClient::DateParts::Date, .date = localization::FormatterClient::DateStyle::Month, .timeZone = localization::FormatterClient::TimeZone::Offset});
    firstDay = static_cast<int>(formatter.getCalendar(language).firstDay);
    for (int column = 0; column < kWeekDays; ++column) {
        const auto weekday = static_cast<localization::FormatterClient::Weekday>((firstDay + column) % kWeekDays);
        weekdayNames[static_cast<std::size_t>(column)] = formatter.getDayName(language, weekday, localization::FormatterClient::Width::Short);
    }

    const int count = localization::Calendar::getDaysInMonth(shownMonth.year, shownMonth.month);
    dayNames.resize(static_cast<std::size_t>(count));
    dayNumbers.resize(static_cast<std::size_t>(count));
    for (int day = 1; day <= count; ++day) {
        dayNumbers[static_cast<std::size_t>(day - 1)] = formatter.formatNumber(language, day, {.minimumFractionDigits = 0, .maximumFractionDigits = 0});
        const Date named{.year = shownMonth.year, .month = shownMonth.month, .day = day};
        dayNames[static_cast<std::size_t>(day - 1)] = formatter.formatDate(language, toSeconds(named), {.parts = localization::FormatterClient::DateParts::Date, .date = localization::FormatterClient::DateStyle::Full, .timeZone = localization::FormatterClient::TimeZone::Offset});
    }
}

// The years take the digits of the language, without marks between their thousands.
void DatePicker::nameYears(Context& context) {
    const std::string_view language = localization::FormatterRules::resolveLanguage(context.getLanguage());
    if (namedYear == firstYear && yearsLanguage == language) {
        return;
    }

    namedYear = firstYear;
    yearsLanguage = language;
    for (int slot = 0; slot < kYears; ++slot) {
        yearNames[static_cast<std::size_t>(slot)] = context.getFormatter().formatNumber(language, static_cast<double>(*firstYear + slot), {.minimumFractionDigits = 0, .maximumFractionDigits = 0, .grouping = false});
    }
}

float DatePicker::measureLeastWidth(Context& context) {
    followText(context);
    const float placeholderWidth = Typography::measure(context, Theme::Font::Body, context.getText(placeholder)).x;
    const float textWidth = Typography::measure(context, Theme::Font::Body, shownText).x;
    return PopupField::measure(context, std::max(placeholderWidth, textWidth)).size.x;
}

math::Vec2 DatePicker::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const PopupField::Measure measured = PopupField::measure(context, 0.0F);
    reportBaseline(measured.baseline);
    return {measureLeastWidth(context), measured.size.y};
}

void DatePicker::render(Context& context, const math::Rect2D&) {
    const math::Rect2D& box = getBounds();
    const Widgets::Interaction state = Widgets::interact(context, box, context.getMetric(Theme::Metric::ControlRadius), "##date");
    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (field.follow(context, popup)) {
        invalidateHighlight();
    }

    if (state.clicked) {
        today = getToday();
        shownMonth = getOpeningMonth();
        firstYear.reset();
        PopupField::open(context, popup);
    }

    if (const std::optional<Date> picked = drawCalendar(context); picked && picked != date) {
        date = picked;
        write(value, *picked);
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.value = value});
    }

    followText(context);
}

// The title switches between the days of a month and the years, whose buttons step through the months or through the groups of years.
std::optional<DatePicker::Date> DatePicker::drawCalendar(Context& context) {
    previousItem = 0;
    nextItem = 0;
    titleItem = 0;
    if (!popup.isShowing(context)) {
        return std::nullopt;
    }

    const float padding = context.getMetric(Theme::Metric::PanelPadding);
    const math::Vec2 size = measureCalendar(context);
    const std::optional<math::Rect2D> box = popup.begin(context, padding, size, getBounds(), size.x + padding * 2.0F);
    if (!box) {
        return std::nullopt;
    }

    context.blockPointer(popup.getFrame());
    const Places places = place(context, *box);
    const bool focusing = popup.isAppearing() || std::exchange(takesFocus, false);
    drawButtons(context, places);
    nameMonth(context);
    drawTitle(context, places);

    std::optional<Date> picked;
    if (firstYear) {
        nameYears(context);
        takesFocus = takesFocus || focusing;
        drawYears(context, places);
    } else {
        picked = drawDays(context, places, focusing);
    }

    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    paintCalendar(painter, context, places);
    context.play(list);

    if (picked) {
        popup.close(context);
    }

    popup.end(context);
    return picked;
}

void DatePicker::drawButtons(Context& context, const Places& places) {
    const std::array<std::pair<const math::Rect2D*, int>, 2> buttons{{{&places.previous, -1}, {&places.next, 1}}};
    for (const auto& [area, step] : buttons) {
        const bool enabled = isStepShown(step);
        const char* label = step < 0 ? "##previous" : "##next";
        ItemStack::Id& item = step < 0 ? previousItem : nextItem;
        item = context.getId(label);
        if (enabled && Widgets::interact(context, *area, area->height * 0.5F, label).clicked) {
            if (firstYear) {
                *firstYear += step * kYears;
            } else {
                shownMonth = getMonth(step);
            }

            context.playSound(Theme::Sound::Step);
        }

        const EngineTexts::Id months = step < 0 ? EngineTexts::Id::PreviousMonth : EngineTexts::Id::NextMonth;
        const EngineTexts::Id years = step < 0 ? EngineTexts::Id::PreviousYears : EngineTexts::Id::NextYears;
        context.getAccessibility().addPart(context, item, *area, Element::Role::Button, context.getText(firstYear ? years : months), enabled ? 0 : Element::Disabled);
    }
}

void DatePicker::drawTitle(Context& context, const Places& places) {
    const Widgets::Interaction state = Widgets::interact(context, places.title, context.getMetric(Theme::Metric::ControlRadius), "##title");
    titleItem = state.id;
    titleState = state.state;
    context.getAccessibility().addPart(context, state.id, places.title, Element::Role::Button, title, firstYear ? Element::Expanded : 0);
    if (!state.clicked) {
        return;
    }

    context.playSound(Theme::Sound::Toggle);
    if (firstYear) {
        firstYear.reset();
        takesFocus = true;
    } else {
        showYears(shownMonth.year);
    }
}

// Each day of the range is a button, while the days outside it are read as disabled and take no press. The focus starts on the date, on today or on the first day of the month, or on the day of the range nearest to it.
std::optional<DatePicker::Date> DatePicker::drawDays(Context& context, const Places& places, bool focusing) {
    AccessibilityTree& tree = context.getAccessibility();
    const int lead = getLeadingDays();
    const int count = localization::Calendar::getDaysInMonth(shownMonth.year, shownMonth.month);
    const int focusDay = getFocusDay();
    dayItems.assign(static_cast<std::size_t>(count), 0);
    dayStates.assign(static_cast<std::size_t>(count), InteractionState{});
    std::optional<Date> picked;
    for (int day = 1; day <= count; ++day) {
        const Date shown{.year = shownMonth.year, .month = shownMonth.month, .day = day};
        const math::Rect2D rect = context.mirror(getDayRect(places, lead + day - 1), places.days);
        const bool pickable = isPickable(shown);
        const auto index = static_cast<std::size_t>(day - 1);
        context.pushId(day);
        if (pickable) {
            const Widgets::Interaction cell = Widgets::interact(context, rect, rect.height * 0.5F, "##day");
            dayItems[index] = cell.id;
            dayStates[index] = cell.state;
            if (focusing && day == focusDay) {
                Widgets::focusItem(context, cell.id, cell.bounds);
            }

            if (cell.clicked) {
                picked = shown;
            }
        } else {
            dayItems[index] = context.getId("##day");
        }

        context.popId();
        const std::uint8_t states = (date == shown ? Element::Selected : 0) | (pickable ? 0 : Element::Disabled);
        tree.addPart(context, dayItems[index], rect, Element::Role::Button, dayNames[index], states);
    }

    return picked;
}

// A year that the person picks shows its days again, and the focus starts on the year of the month that shows.
void DatePicker::drawYears(Context& context, const Places& places) {
    const std::int64_t first = *firstYear;
    const bool focusing = std::exchange(takesFocus, false);
    dayItems.assign(kYears, 0);
    dayStates.assign(kYears, InteractionState{});
    for (int slot = 0; slot < kYears; ++slot) {
        const std::int64_t year = first + slot;
        if (year > kMaxYear) {
            break;
        }

        const math::Rect2D rect = context.mirror(getYearRect(places, slot), places.days);
        const bool pickable = isYearShown(year);
        const auto index = static_cast<std::size_t>(slot);
        context.pushId(static_cast<int>(year));
        if (pickable) {
            const Widgets::Interaction cell = Widgets::interact(context, rect, rect.height * 0.5F, "##year");
            dayItems[index] = cell.id;
            dayStates[index] = cell.state;
            if (focusing && year == shownMonth.year) {
                Widgets::focusItem(context, cell.id, cell.bounds);
            }

            if (cell.clicked) {
                shownMonth = getMonthOfYear(year);
                firstYear.reset();
                takesFocus = true;
                context.playSound(Theme::Sound::Step);
            }
        } else {
            dayItems[index] = context.getId("##year");
        }

        context.popId();
        const std::uint8_t states = (year == shownMonth.year ? Element::Selected : 0) | (pickable ? 0 : Element::Disabled);
        context.getAccessibility().addPart(context, dayItems[index], rect, Element::Role::Button, yearNames[index], states);
    }
}

// The title names the month and its year as the language writes them, and the arrows of the buttons point away from it.
void DatePicker::paintCalendar(Painter& painter, Context& context, const Places& places) const {
    if (titleState.has(InteractionState::State::Pressed) || titleState.has(InteractionState::State::Hovered)) {
        const Theme::Color fill = titleState.has(InteractionState::State::Pressed) ? Theme::Color::Pressed : Theme::Color::Hover;
        Surfaces::fill(painter, places.title, context.getColor(fill), context.getMetric(Theme::Metric::ControlRadius));
    }

    Typography::drawAligned(painter, context, Theme::Font::Body, places.title, context.getColor(firstYear ? Theme::Color::Accent : Theme::Color::Text), title, Alignment::Center);
    paintRing(painter, context, places.title, titleItem);

    const bool mirrored = context.isRightToLeft();
    const std::array<std::pair<const math::Rect2D*, ItemStack::Id>, 2> buttons{{{&places.previous, previousItem}, {&places.next, nextItem}}};
    for (std::size_t index = 0; index < buttons.size(); ++index) {
        const auto& [area, item] = buttons[index];
        const bool backward = index == 0;
        const FocusDirection direction = backward != mirrored ? FocusDirection::Left : FocusDirection::Right;
        const math::Color color = context.getColor(isStepShown(backward ? -1 : 1) ? Theme::Color::Text : Theme::Color::TextDisabled);
        Widgets::arrow(painter, context, area->getCenter(), area->height * 0.2F, direction, color);
        paintRing(painter, context, *area, item);
    }

    // A press of this frame may switch between the days and the years, which draw in the next one.
    if (firstYear && dayItems.size() == static_cast<std::size_t>(kYears)) {
        paintYears(painter, context, places);
    } else if (!firstYear && dayItems.size() == dayNumbers.size()) {
        paintWeekdays(painter, context, places);
        paintDays(painter, context, places);
    }
}

// The names of the days start from the first day of the language.
void DatePicker::paintWeekdays(Painter& painter, Context& context, const Places& places) const {
    const math::Color muted = context.getColor(Theme::Color::TextMuted);
    for (int column = 0; column < kWeekDays; ++column) {
        const math::Rect2D name = context.mirror({places.weekdays.x + places.cell * static_cast<float>(column), places.weekdays.y, places.cell, places.weekdays.height}, places.weekdays);
        Typography::drawAligned(painter, context, Theme::Font::Caption, name, muted, weekdayNames[static_cast<std::size_t>(column)], Alignment::Center);
    }
}

void DatePicker::paintDays(Painter& painter, Context& context, const Places& places) const {
    const int lead = getLeadingDays();
    for (std::size_t index = 0; index < dayItems.size(); ++index) {
        const int day = static_cast<int>(index) + 1;
        const Date shown{.year = shownMonth.year, .month = shownMonth.month, .day = day};
        const math::Rect2D rect = context.mirror(getDayRect(places, lead + day - 1), places.days);
        const math::Rect2D circle = rect.expanded(-rect.height * 0.08F);
        const bool pickable = isPickable(shown);
        const Theme::Color ink = paintCell(painter, context, circle, dayStates[index], date == shown, shown == today, pickable);
        Typography::drawAligned(painter, context, Theme::Font::Body, rect, context.getColor(ink), dayNumbers[index], Alignment::Center);
        if (pickable) {
            paintRing(painter, context, circle, dayItems[index]);
        }
    }
}

void DatePicker::paintYears(Painter& painter, Context& context, const Places& places) const {
    for (int slot = 0; slot < kYears; ++slot) {
        const auto index = static_cast<std::size_t>(slot);
        const std::int64_t year = *firstYear + slot;
        if (year > kMaxYear) {
            break;
        }

        const math::Rect2D rect = context.mirror(getYearRect(places, slot), places.days);
        const math::Rect2D pill = rect.expanded(-rect.height * 0.08F);
        const bool pickable = isYearShown(year);
        const Theme::Color ink = paintCell(painter, context, pill, dayStates[index], year == shownMonth.year, year == today.year, pickable);
        Typography::drawAligned(painter, context, Theme::Font::Body, rect, context.getColor(ink), yearNames[index], Alignment::Center);
        if (pickable) {
            paintRing(painter, context, pill, dayItems[index]);
        }
    }
}

// The picked one fills with the accent, one under the pointer or a press fills with the color of the hover or the press, the one of today wears a ring of the accent, and those outside the range show disabled.
Theme::Color DatePicker::paintCell(Painter& painter, Context& context, const math::Rect2D& area, const InteractionState& state, bool selected, bool marked, bool pickable) const {
    const float radius = area.height * 0.5F;
    if (selected) {
        Surfaces::fill(painter, area, context.getColor(Theme::Color::Accent), radius);
    } else if (state.has(InteractionState::State::Pressed) || state.has(InteractionState::State::Hovered)) {
        const Theme::Color fill = state.has(InteractionState::State::Pressed) ? Theme::Color::Pressed : Theme::Color::Hover;
        Surfaces::fill(painter, area, context.getColor(fill), radius);
    }

    if (marked && !selected) {
        painter.drawOutline(area, radius, context.getMetric(Theme::Metric::BorderWidth) * 1.5F, context.getColor(Theme::Color::Accent));
    }

    if (selected) {
        return Theme::Color::OnAccent;
    }

    return pickable ? Theme::Color::Text : Theme::Color::TextDisabled;
}

// The rings of the focus paint over the calendar, since the layers of the field lie under its popup.
void DatePicker::paintRing(Painter& painter, Context& context, const math::Rect2D& area, ItemStack::Id item) const {
    if (item == 0 || !context.getFocus().isRingShown(item)) {
        return;
    }

    const graphics2d::Box2D::Outline& outline = getPartStyle("focusRing").box.outline;
    Widgets::paintFocusRing(painter, context, area.expanded(outline.offset + outline.width), area.height * 0.5F, false, outline);
}

void DatePicker::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const bool empty = !date;
    PopupField::paint(painter, context, paintContext.getContent(), empty ? context.getText(placeholder) : std::string_view(shownText), empty);
}

void DatePicker::paintHighlight(PaintContext& paintContext, Painter& painter) {
    field.paintHighlight(painter, paintContext.getContext(), paintContext.getBounds(), getInteraction().has(InteractionState::State::Hovered));
}

// Screen readers read the field as a box of choices whose value is the date as the field shows it.
bool DatePicker::describeAccessibility(Context& context, Element& element) const {
    element.role = Element::Role::ComboBox;
    element.value.assign(date ? std::string_view(shownText) : context.getText(placeholder));
    element.actions = Element::Activate;
    return true;
}

void DatePicker::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Component::writeDefaultStyle(context, style);
    Popup::writeDefaultStyle(context, style);
}

} // namespace haylen::ui
