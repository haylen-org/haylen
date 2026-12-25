#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class InspectorTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A number with a range, a unit and a hint, a color and a read-only text, in two groups.
    // clang-format off
    static constexpr const char* kInspector = R"({"kind": "inspector", "id": "inspector", "height": 700, "properties": [
        {"name": "speed", "type": "number", "group": "Motion", "min": 0, "max": 10, "unit": "m/s", "hint": "How fast the boat sails."},
        {"name": "tint", "type": "color", "group": "Look"},
        {"name": "title", "type": "string", "group": "Look", "readOnly": true}
    ], "values": {"speed": 2, "tint": "#ff8800", "title": "Boat"}})";
    // clang-format on

    std::shared_ptr<Gui> mountInspector(const std::string& inspector = kInspector) {
        auto gui = mount(R"({"kind": "column", "children": [)" + inspector + "]}");
        frames(2);
        return gui;
    }

    // Changes a field of the editor of a row as the cell of the row does when the person changes its control.
    void change(const Gui& gui, std::size_t row, std::string_view field, const core::Json& value) {
        gui.getCollection("inspector").getSource()->setValue(row, field, value);
        frames(1);
    }

    // The texts of the last frame that are one of the names, from the top down.
    [[nodiscard]] std::vector<std::string> getNames(std::initializer_list<std::string_view> names) {
        std::vector<std::pair<float, std::string>> found;
        for (const DrawListPlayer::DrawnText& text : inspect(getUi()).texts) {
            if (std::ranges::find(names, text.content) != names.end()) {
                found.emplace_back(text.origin.y, text.content);
            }
        }

        std::ranges::sort(found);
        std::vector<std::string> sorted;
        for (const auto& [top, name] : found) {
            sorted.push_back(name);
        }

        return sorted;
    }

    [[nodiscard]] static core::Json getValues(const Gui& gui) {
        const std::optional<core::Json> properties = gui.getProperties("inspector");
        EXPECT_TRUE(properties.has_value());
        return properties ? properties->at("values") : core::Json();
    }

    [[nodiscard]] std::string problem(const std::string& properties) {
        try {
            static_cast<void>(getUi().createGui(core::Json::parse(R"({"kind": "inspector", )" + properties + "}")));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

// Every group starts with a row of its name, and each property shows its name with its unit, and its hint under the pointer.
TEST_F(InspectorTest, ShowsTheRowsOfGroupsAndProperties) {
    auto gui = mountInspector();
    EXPECT_EQ(getNames({"Motion", "speed", "Look", "tint", "title"}), (std::vector<std::string>{"Motion", "speed", "Look", "tint", "title"}));

    const math::Vec2 speed = findDrawnText(getUi(), "speed").origin;
    EXPECT_NEAR(findDrawnText(getUi(), "m/s").origin.y, speed.y, 1.0F);
    pointer(platform::Event::Type::MouseMove, speed + math::Vec2{4.0F, 4.0F});
    frames(static_cast<int>(getMetric(Theme::Metric::TooltipDelay) * 60.0F) + 5);
    EXPECT_EQ(getNames({"How fast the boat sails."}).size(), 1U);
}

// The column of the labels grows with the text, so a larger text cuts no label that the usual size shows whole.
TEST_F(InspectorTest, GrowsTheLabelsOfTheRowsWithTheText) {
    auto gui = mountInspector(R"({"kind": "inspector", "id": "inspector", "width": 900, "height": 700, "properties": [{"name": "title", "type": "string"}], "values": {"title": "Boat"}})");
    const float usual = findDrawnText(getUi(), "Boat").origin.x;
    getUi().setTextScale(2.0F);
    frames(4);
    EXPECT_GT(findDrawnText(getUi(), "Boat").origin.x, usual + 100.0F);
}

// A group whose properties do not follow each other shows its title above each part of it.
TEST_F(InspectorTest, ShowsAGroupThatComesBackFurtherDown) {
    auto gui = mountInspector(R"({"kind": "inspector", "id": "inspector", "height": 700, "properties": [{"name": "a", "type": "number", "group": "One"}, {"name": "b", "type": "number", "group": "Two"}, {"name": "c", "type": "number", "group": "One"}]})");
    EXPECT_EQ(getNames({"One", "Two", "a", "b", "c"}), (std::vector<std::string>{"One", "a", "Two", "b", "One", "c"}));
}

// The fields of an editor that fit side by side take one line, so their row is as tall as the row of an editor of one field.
TEST_F(InspectorTest, KeepsARowOfSeveralFieldsAsTallAsTheirLine) {
    auto gui = mountInspector(R"({"kind": "inspector", "id": "inspector", "width": 900, "height": 700, "properties": [{"name": "above", "type": "string"}, {"name": "sides", "type": "edges"}, {"name": "below", "type": "string"}, {"name": "last", "type": "string"}]})");
    const float above = findDrawnText(getUi(), "above").origin.y;
    const float sides = findDrawnText(getUi(), "sides").origin.y;
    const float below = findDrawnText(getUi(), "below").origin.y;
    const float last = findDrawnText(getUi(), "last").origin.y;
    EXPECT_NEAR(sides - above, last - below, 1.0F);
    EXPECT_NEAR(below - sides, last - below, 1.0F);
}

// An edit changes the value at once and reports it with the events of the next frame, quick edits of one property take one undo, and redo applies them again.
TEST_F(InspectorTest, MergesQuickEditsOfOnePropertyIntoOneUndo) {
    auto gui = mountInspector();
    change(*gui, 1, "value", 3.0);
    change(*gui, 1, "value", 4.0);
    EXPECT_EQ(getValues(*gui).at("speed"), 4.0);
    EXPECT_EQ(findLastEvent("edit").value, (core::Json{{"property", "speed"}, {"action", "edit"}, {"canUndo", true}, {"canRedo", false}}));

    gui->command(getUi().getContext(), "inspector", "undo", core::Json::object());
    frames(2);
    EXPECT_EQ(getValues(*gui).at("speed"), 2);
    EXPECT_EQ(findLastEvent("edit").value, (core::Json{{"property", "speed"}, {"action", "undo"}, {"canUndo", false}, {"canRedo", true}}));

    gui->command(getUi().getContext(), "inspector", "redo", core::Json::object());
    frames(1);
    EXPECT_EQ(getValues(*gui).at("speed"), 4.0);
}

// Edits further apart than the time of a merge, or of another property, each take an undo of their own.
TEST_F(InspectorTest, KeepsSlowEditsAndOtherPropertiesApart) {
    auto gui = mountInspector();
    change(*gui, 1, "value", 3.0);
    frames(40);
    change(*gui, 1, "value", 5.0);
    change(*gui, 3, "value", "#FF0000FF");

    gui->command(getUi().getContext(), "inspector", "undo", core::Json::object());
    frames(1);
    EXPECT_EQ(getValues(*gui).at("speed"), 5.0);
    EXPECT_NE(getValues(*gui).at("tint"), "#FF0000FF");

    gui->command(getUi().getContext(), "inspector", "undo", core::Json::object());
    frames(1);
    EXPECT_EQ(getValues(*gui).at("speed"), 3.0);
}

// A read-only property keeps its value, and a change that its editor cannot read shows the value as it was.
TEST_F(InspectorTest, KeepsTheValueOfChangesThatMakeNoValue) {
    auto gui = mountInspector();
    change(*gui, 4, "value", "Ship");
    change(*gui, 1, "value", "fast");
    EXPECT_EQ(getValues(*gui).at("title"), "Boat");
    EXPECT_EQ(getValues(*gui).at("speed"), 2);
    EXPECT_EQ(countEvents("inspector:edit"), 0U);

    // The row shows the value again in the frame after the refused change.
    frames(1);
    core::Json value;
    gui->getCollection("inspector").getSource()->readValue(1, "value", value);
    EXPECT_EQ(value, 2.0);
}

// The editor that a plugin adds for a property shows it instead of the editor of its type, and leaves with its owner.
TEST_F(InspectorTest, ShowsAPropertyWithTheEditorOfAPlugin) {
    std::optional<core::LifetimeSource> owner(std::in_place);
    PropertyEditors& editors = getUi().getComponents().getPropertyEditors();
    // clang-format off
    const PropertyEditors::Editor percent{
        .cell = {{"kind", "slider"}, {"min", 0}, {"max", 100}, {"bind", {{"value", "percent"}}}},
        .show = [](const PropertyEditors::Field&, const core::Variant& value, core::Json& fields) { fields["percent"] = value.getNumber() * 10.0; },
        .read = [](const PropertyEditors::Field&, const core::Variant&, std::string_view, const core::Json& value) { return core::Variant::fromNumber(value.get<double>() / 10.0); },
        .accepts = {},
    };
    // clang-format on
    const core::Connection registration = editors.add({.type = {}, .property = "speed"}, percent, owner->getLifetime());

    auto gui = mountInspector();
    core::Json value;
    gui->getCollection("inspector").getSource()->readValue(1, "percent", value);
    EXPECT_EQ(value, 20.0);
    change(*gui, 1, "percent", 70.0);
    EXPECT_EQ(getValues(*gui).at("speed"), 7.0);

    owner.reset();
    frames(2);
    gui->getCollection("inspector").getSource()->readValue(1, "percent", value);
    EXPECT_TRUE(value.is_null());

    // An editor that comes while the inspector shows its rows takes the row of its property too.
    const core::LifetimeSource later;
    const core::Connection laterRegistration = editors.add({.type = {}, .property = "speed"}, percent, later.getLifetime());
    frames(2);
    gui->getCollection("inspector").getSource()->readValue(1, "percent", value);
    EXPECT_EQ(value, 70.0);
}

TEST_F(InspectorTest, RefusesPropertiesAndValuesThatDoNotFit) {
    EXPECT_EQ(problem(R"("properties": [{"name": "speed"}])"), "The property \"properties\" of an \"inspector\" gives the property \"speed\" no type, such as \"number\" or \"color\".");
    EXPECT_EQ(problem(R"("properties": [{"name": "speed", "type": "number", "min": 1}])"), "The property \"properties\" of an \"inspector\" gives the property \"speed\" one end of a range, so give it both \"min\" and \"max\".");
    EXPECT_EQ(problem(R"("properties": [{"name": "mode", "type": "choice"}])"), "The property \"properties\" of an \"inspector\" gives the property \"mode\" of the type \"choice\" no \"choices\".");
    EXPECT_EQ(problem(R"("properties": [{"name": "speed", "type": "number"}], "values": {"speed": "fast"})"), "The property \"values\" of an \"inspector\" gives the property \"speed\" a value that its type \"number\" does not take.");
}

} // namespace haylen::ui
