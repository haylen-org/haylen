#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Gui.hpp"
#include "runtime/headless/Device.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class DatePickerTest : public ::testing::Test, public test::UiFixture {
  protected:
    void SetUp() override {
        getFixture().device().setAccessibilityTreeWanted(true);
        localization::Catalog& catalog = getEngine().getService<localization::Catalog>();
        catalog.addTexts("en", core::JsonReader(core::Json::object(), "locale/texts.json"));
        catalog.addTexts("de", core::JsonReader(core::Json::object(), "locale/texts.json"));
        catalog.setLanguage("en");
    }

    std::shared_ptr<Gui> mountPicker(const std::string& properties) {
        auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "datePicker", "id": "date", "width": 240, "accessibilityLabel": "Day", )" + properties + "}]}");
        frames(3);
        return gui;
    }

    void openCalendar(const Gui& gui) {
        click(gui, "date");
        frames(3);
    }

    // The element with the label in the last accessibility tree the platform received, which throws when the tree has no such element.
    [[nodiscard]] platform::AccessibilityElement findElement(std::string_view label) {
        const auto& trees = getFixture().device().getAccessibilityTrees();
        if (trees.empty()) {
            throw std::runtime_error("The platform received no accessibility tree.");
        }

        const std::vector<platform::AccessibilityElement>& elements = trees.back().elements;
        const auto found = std::ranges::find(elements, label, &platform::AccessibilityElement::label);
        if (found == elements.end()) {
            throw std::runtime_error("The accessibility tree has no element \"" + std::string(label) + "\".");
        }

        return *found;
    }

    void pressElement(std::string_view label) {
        click(findElement(label).bounds.getCenter());
        frames(2);
    }

    [[nodiscard]] bool hasDrawnText(std::string_view content) {
        const std::vector<DrawListPlayer::DrawnText> texts = inspect(getUi()).texts;
        return std::ranges::any_of(texts, [content](const DrawListPlayer::DrawnText& text) { return text.content == content; });
    }

    [[nodiscard]] std::string readError(const std::string& properties) {
        try {
            static_cast<void>(getUi().createGui(core::Json::parse(R"({"kind": "datePicker", )" + properties + "}")));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

// The field writes its date in the pattern of the style and the language, and writes it again when the language changes.
TEST_F(DatePickerTest, WritesTheDateInThePatternOfTheLanguage) {
    auto gui = mountPicker(R"("value": "2026-12-21")");
    EXPECT_TRUE(hasDrawnText("Dec 21, 2026"));

    getEngine().getService<localization::Catalog>().setLanguage("de");
    frames(3);
    EXPECT_TRUE(hasDrawnText("21.12.2026"));
    EXPECT_EQ(findElement("Day").value, "21.12.2026");

    auto empty = mountPicker(R"("placeholder": "Pick a day", "dateStyle": "full")");
    EXPECT_TRUE(hasDrawnText("Pick a day"));
}

// The weeks of the calendar start on the first day of the language, which is Sunday in English and Monday in German, with the names of the days and the month in that language.
TEST_F(DatePickerTest, StartsTheWeeksOnTheFirstDayOfTheLanguage) {
    auto gui = mountPicker(R"("value": "2026-12-21")");
    openCalendar(*gui);
    EXPECT_TRUE(hasDrawnText("December 2026"));
    EXPECT_LT(findDrawnText(getUi(), "Sun").origin.x, findDrawnText(getUi(), "Mon").origin.x);

    getEngine().getService<localization::Catalog>().setLanguage("de");
    frames(3);
    EXPECT_TRUE(hasDrawnText("Dezember 2026"));
    EXPECT_LT(findDrawnText(getUi(), "Mo").origin.x, findDrawnText(getUi(), "So").origin.x);
    EXPECT_LT(findDrawnText(getUi(), "Sa").origin.x, findDrawnText(getUi(), "So").origin.x);

    // The first of December 2026 is a Tuesday, the second cell of a German week.
    const math::Rect2D first = findElement("Dienstag, 1. Dezember 2026").bounds;
    const math::Rect2D monday = findElement("Montag, 7. Dezember 2026").bounds;
    EXPECT_GT(first.x, monday.x);
    EXPECT_LT(first.y, monday.y);
}

// A press on a day picks it, closes the calendar and writes the new date, while the buttons step through the months.
TEST_F(DatePickerTest, PicksADayAndStepsThroughTheMonths) {
    auto gui = mountPicker(R"("value": "2026-12-21")");
    openCalendar(*gui);
    EXPECT_NE(findElement("Monday, December 21, 2026").states & platform::AccessibilityElement::Selected, 0);

    pressElement("Next month");
    EXPECT_TRUE(hasDrawnText("January 2027"));
    pressElement("Previous month");
    pressElement("Tuesday, December 15, 2026");
    EXPECT_EQ(findLastEvent("change").value.at("value"), "2026-12-15");
    frames(getTransitionFrames());
    EXPECT_FALSE(hasDrawnText("December 2026"));
    EXPECT_TRUE(hasDrawnText("Dec 15, 2026"));
}

// The title writes the month and the year in the order of the language.
TEST_F(DatePickerTest, WritesTheTitleInTheOrderOfTheLanguage) {
    localization::Catalog& catalog = getEngine().getService<localization::Catalog>();
    catalog.addTexts("ja", core::JsonReader(core::Json::object(), "locale/texts.json"));
    catalog.setLanguage("ja");
    auto gui = mountPicker(R"("value": "2026-12-21")");
    openCalendar(*gui);
    EXPECT_TRUE(hasDrawnText("2026年12月"));
}

// A press on the title shows the years, so a day of long ago takes a few presses, and a year at an end of the range opens on a month of the range.
TEST_F(DatePickerTest, PicksAYearFromTheTitle) {
    auto gui = mountPicker(R"("value": "2026-12-21", "minimum": "1920-01-01", "maximum": "2026-12-31")");
    openCalendar(*gui);
    pressElement("December 2026");
    EXPECT_NE(findElement("2026").states & platform::AccessibilityElement::Selected, 0);
    EXPECT_NE(findElement("2027").states & platform::AccessibilityElement::Disabled, 0);
    EXPECT_NE(findElement("Next years").states & platform::AccessibilityElement::Disabled, 0);

    pressElement("Previous years");
    pressElement("Previous years");
    pressElement("1980");
    EXPECT_TRUE(hasDrawnText("December 1980"));
    for (int step = 0; step < 6; ++step) {
        pressElement("Previous month");
    }

    pressElement("Sunday, June 15, 1980");
    EXPECT_EQ(findLastEvent("change").value.at("value"), "1980-06-15");
    getUi().unmount(*gui);

    auto later = mountPicker(R"("value": "2026-03-10", "minimum": "2024-06-05")");
    openCalendar(*later);
    pressElement("March 2026");
    pressElement("2024");
    EXPECT_TRUE(hasDrawnText("June 2024"));
}

// The days outside the range read as disabled and take no press, and the buttons of the months outside it do nothing.
TEST_F(DatePickerTest, KeepsTheDaysOutsideTheRangeFromBeingPicked) {
    auto gui = mountPicker(R"("value": "2026-12-21", "minimum": "2026-12-10", "maximum": "2026-12-24")");
    openCalendar(*gui);
    EXPECT_NE(findElement("Wednesday, December 9, 2026").states & platform::AccessibilityElement::Disabled, 0);
    EXPECT_NE(findElement("Previous month").states & platform::AccessibilityElement::Disabled, 0);
    EXPECT_NE(findElement("Next month").states & platform::AccessibilityElement::Disabled, 0);

    clearEvents();
    pressElement("Wednesday, December 9, 2026");
    pressElement("Next month");
    EXPECT_TRUE(hasDrawnText("December 2026"));
    EXPECT_EQ(countEvents("date:change"), 0U);

    // A calendar without a date opens on the month of the range.
    getUi().unmount(*gui);
    auto later = mountPicker(R"("minimum": "2090-03-12")");
    openCalendar(*later);
    EXPECT_TRUE(hasDrawnText("March 2090"));

    // The focus waits on the first day of the range, so accept picks it.
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(findLastEvent("change").value.at("value"), "2090-03-12");
}

TEST_F(DatePickerTest, RefusesDatesThatAreNotWrittenAsADayOfTheCalendar) {
    const std::string written = "The property \"value\" of a \"datePicker\" must be a date from \"0001-01-01\" to \"9999-12-31\" written as \"YYYY-MM-DD\", such as \"2026-12-21\", or empty.";
    EXPECT_EQ(readError(R"("value": "2026-02-29")"), written);
    EXPECT_EQ(readError(R"("value": "21/12/2026")"), written);
    EXPECT_EQ(readError(R"("minimum": "2026-12-24", "maximum": "2026-12-10")"), "The property \"maximum\" of a \"datePicker\" must leave \"maximum\" on or after \"minimum\".");
    EXPECT_EQ(readError(R"("dateStyle": "tiny")").find("The property \"dateStyle\" of a \"datePicker\""), 0U);
}

} // namespace haylen::ui
