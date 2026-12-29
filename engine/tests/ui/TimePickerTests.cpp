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
#include "haylen/localization/Catalog.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Gui.hpp"
#include "runtime/headless/Device.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class TimePickerTest : public ::testing::Test, public test::UiFixture {
  protected:
    void SetUp() override {
        getFixture().device().setAccessibilityTreeWanted(true);
        localization::Catalog& catalog = getEngine().getService<localization::Catalog>();
        catalog.addTexts("en", core::JsonReader(core::Json::object(), "locale/texts.json"));
        catalog.addTexts("de", core::JsonReader(core::Json::object(), "locale/texts.json"));
        catalog.setLanguage("en");
    }

    std::shared_ptr<Gui> mountPicker(const std::string& properties) {
        auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "timePicker", "id": "time", "width": 240, "accessibilityLabel": "Alarm", )" + properties + "}]}");
        frames(3);
        click(*gui, "time");
        frames(3);
        return gui;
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
            static_cast<void>(getUi().createGui(core::Json::parse(R"({"kind": "timePicker", )" + properties + "}")));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

// A clock of twelve hours shows the hours from 12 to 11 with the periods of the day, which English writes after a narrow space that keeps the line, while a clock of the 24 hours shows every hour and no period.
TEST_F(TimePickerTest, CountsTheHoursAsTheClockOfTheLanguage) {
    auto gui = mountPicker(R"("value": "14:30", "minuteStep": 15)");
    EXPECT_EQ(findElement("Alarm").value, "2:30\u202FPM");
    EXPECT_TRUE(hasDrawnText("12"));
    EXPECT_TRUE(hasDrawnText("PM"));
    EXPECT_TRUE(hasDrawnText("45"));
    EXPECT_FALSE(hasDrawnText("13"));
    EXPECT_FALSE(hasDrawnText("05"));

    getEngine().getService<localization::Catalog>().setLanguage("de");
    frames(3);
    EXPECT_EQ(findElement("Alarm").value, "14:30");
    EXPECT_TRUE(hasDrawnText("23"));
    EXPECT_FALSE(hasDrawnText("PM"));
}

// An hour or a period changes one part of the time and keeps the clock open, and a minute finishes the time and closes it.
TEST_F(TimePickerTest, PicksTheHourThePeriodAndTheMinute) {
    auto gui = mountPicker(R"("value": "14:30")");
    pressElement("9:30\u202FPM");
    EXPECT_EQ(findLastEvent("change").value.at("value"), "21:30");
    pressElement("AM");
    EXPECT_EQ(findLastEvent("change").value.at("value"), "09:30");
    EXPECT_NE(findElement("9:30\u202FAM").states & platform::AccessibilityElement::Selected, 0);

    pressElement("9:45\u202FAM");
    EXPECT_EQ(findLastEvent("change").value.at("value"), "09:45");
    frames(getTransitionFrames());
    EXPECT_FALSE(hasDrawnText("AM"));
    EXPECT_EQ(findElement("Alarm").value, "9:45\u202FAM");
}

TEST_F(TimePickerTest, RefusesTimesAndStepsThatDoNotFitAClock) {
    const std::string written = "The property \"value\" of a \"timePicker\" must be a time from \"00:00\" to \"23:59\" written as \"HH:MM\", such as \"09:30\", or empty.";
    EXPECT_EQ(readError(R"("value": "24:00")"), written);
    EXPECT_EQ(readError(R"("value": "9:30")"), written);
    EXPECT_EQ(readError(R"("value": "1a:30")"), written);
    EXPECT_EQ(readError(R"("minuteStep": 7)"), "The property \"minuteStep\" of a \"timePicker\" must divide 60, such as 5, 10 or 15.");
}

} // namespace haylen::ui
