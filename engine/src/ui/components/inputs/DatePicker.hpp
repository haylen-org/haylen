#pragma once

#include <array>
#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Popup.hpp"
#include "ui/components/PopupField.hpp"

namespace haylen::ui {

class Painter;

// A field with a date, written in the patterns of the language of the catalog, that opens a calendar of a month whose weeks start on the first day of that language, with the names of its days and months, and whose days outside the range of the field cannot be picked. A press on the title of the month shows the years, so a day of long ago is a few presses away.
class DatePicker final : public Component {
  public:
    // The date that the person picked, written as `YYYY-MM-DD`.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string value;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("DatePickerChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::value>("value");
        }
    };

    static constexpr std::int64_t kMaxYear = 9999;

    static void describe(KindBuilder<DatePicker>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    void completeProperties(const PropertyReader& reader) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    [[nodiscard]] float measureLeastWidth(Context& context) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // A day of the proleptic Gregorian calendar, with the month and the day counted from 1.
    struct Date {
        std::int64_t year = 1970;
        int month = 1;
        int day = 1;

        [[nodiscard]] auto operator<=>(const Date&) const = default;
    };

    // Where the parts of the calendar lie: the buttons of the month before and after and the title between them, the names of the days of the week, and the grid of the days.
    struct Places {
        math::Rect2D previous;
        math::Rect2D next;
        math::Rect2D title;
        math::Rect2D weekdays;
        math::Rect2D days;
        float cell = 0.0F;
    };

    static constexpr int kWeekDays = 7;
    static constexpr int kWeeks = 6;

    // The years that show at once, in rows of so many.
    static constexpr int kYearColumns = 4;
    static constexpr int kYears = 24;
    static constexpr std::int64_t kSecondsPerDay = 86400;

    // Reads a date written as `YYYY-MM-DD` from year 1 to 9999, or nothing for an empty text.
    [[nodiscard]] static std::optional<Date> parse(const PropertyReader& reader, std::string_view name, std::string_view text);
    static void write(std::string& out, const Date& date);
    [[nodiscard]] static std::int64_t toSeconds(const Date& date) noexcept;
    [[nodiscard]] static Date getToday();

    // The month whose days the calendar shows when it opens: the month of the date, or of today, held inside the range.
    [[nodiscard]] Date getOpeningMonth() const;
    [[nodiscard]] bool isPickable(const Date& date) const noexcept;
    [[nodiscard]] bool isMonthShown(const Date& month) const noexcept;

    // Whether the button of a step, back or forward, has a month or years to show.
    [[nodiscard]] bool isStepShown(int step) const noexcept;

    // The first day of the month `step` months after the shown one.
    [[nodiscard]] Date getMonth(int step) const noexcept;

    [[nodiscard]] Places place(Context& context, const math::Rect2D& box) const;
    [[nodiscard]] math::Vec2 measureCalendar(Context& context) const;
    [[nodiscard]] math::Rect2D getDayRect(const Places& places, int slot) const noexcept;
    [[nodiscard]] math::Rect2D getYearRect(const Places& places, int slot) const noexcept;

    // Whether a day of the year can be picked, and the month of the year that shows once the person picks the year, the shown one or the nearest one inside the range.
    [[nodiscard]] bool isYearShown(std::int64_t year) const noexcept;
    [[nodiscard]] Date getMonthOfYear(std::int64_t year) const noexcept;
    void showYears(std::int64_t year);
    [[nodiscard]] int getFocusDay() const noexcept;
    [[nodiscard]] int getLeadingDays() const;

    // Follows the language and the date, and writes the text of the field and the names of the shown month or of the shown years again when either changed.
    void followText(Context& context);
    void nameMonth(Context& context);
    void nameYears(Context& context);

    // Draws the calendar while it is open, and returns the day that the person picked.
    [[nodiscard]] std::optional<Date> drawCalendar(Context& context);
    void drawButtons(Context& context, const Places& places);
    void drawTitle(Context& context, const Places& places);
    [[nodiscard]] std::optional<Date> drawDays(Context& context, const Places& places, bool focusing);
    void drawYears(Context& context, const Places& places);
    void paintCalendar(Painter& painter, Context& context, const Places& places) const;
    void paintWeekdays(Painter& painter, Context& context, const Places& places) const;
    void paintYears(Painter& painter, Context& context, const Places& places) const;

    // Fills a cell that the person picks, marks the one of today and returns the color of its text.
    [[nodiscard]] Theme::Color paintCell(Painter& painter, Context& context, const math::Rect2D& area, const InteractionState& state, bool selected, bool marked, bool pickable) const;
    void paintDays(Painter& painter, Context& context, const Places& places) const;
    void paintRing(Painter& painter, Context& context, const math::Rect2D& area, ItemStack::Id item) const;

    std::string value;
    std::string minimum;
    std::string maximum;
    TextValue placeholder;
    localization::FormatterClient::DateStyle dateStyle = localization::FormatterClient::DateStyle::Medium;

    std::optional<Date> date;
    std::optional<Date> lowest;
    std::optional<Date> highest;

    Popup popup{"##calendar"};
    PopupField field;

    // The month that the calendar shows, as its first day, and today, which the calendar marks, read as it opens.
    Date shownMonth;
    Date today;

    // The first year of the years that show in place of the days, or nothing while the days show, and whether the days or the years take the focus as they show next.
    std::optional<std::int64_t> firstYear;
    bool takesFocus = false;

    // The text of the field, the names of the days that screen readers read and the names that the calendar shows, from the first day of the week, with the language, the date, the style and the month they were written for.
    std::string shownText;
    std::string textLanguage;
    std::optional<Date> textDate;
    localization::FormatterClient::DateStyle textStyle = localization::FormatterClient::DateStyle::Medium;
    std::vector<std::string> dayNames;
    std::vector<std::string> dayNumbers;
    std::string title;
    std::array<std::string, kWeekDays> weekdayNames;
    int firstDay = 0;
    std::string namesLanguage;
    std::optional<Date> namedMonth;
    std::array<std::string, kYears> yearNames;
    std::string yearsLanguage;
    std::optional<std::int64_t> namedYear;

    // The items of the buttons, the title and the days or the years of the open calendar, for their rings of the focus.
    ItemStack::Id previousItem = 0;
    ItemStack::Id nextItem = 0;
    ItemStack::Id titleItem = 0;
    InteractionState titleState;
    std::vector<ItemStack::Id> dayItems;
    std::vector<InteractionState> dayStates;
};

} // namespace haylen::ui
