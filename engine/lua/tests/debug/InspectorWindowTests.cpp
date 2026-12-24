#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>

#include "debug/InspectorWindow.hpp"
#include "debug/WindowFrame.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::debug {

class InspectorWindowTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    // A native object whose type gives its properties groups, a hint, a range, a unit and the names of an enum.
    class Probe final {
      public:
        static void describe(haylen::core::TypeBuilder<Probe>& type) {
            type.name("TestProbe");
            type.field<&Probe::mode>("mode", {.flags = {.inspect = true}});
            type.field<&Probe::speed>("speed", {.flags = {.inspect = true}, .range = haylen::core::TypeDescriptor::Range{.min = 0.0, .max = 10.0, .step = 0.5}, .unit = "meters per second", .group = "Motion", .hint = "How fast the probe moves."});
            type.field<&Probe::title>("title", {.flags = {.inspect = true}, .group = "Look"});
            type.field<&Probe::turn>("turn", {.flags = {.inspect = true}, .group = "Motion"});
        }

        haylen::core::ProcessMode mode = haylen::core::ProcessMode::Pausable;
        double speed = 2.5;
        std::string title = "Scout";
        double turn = 1.0;
        haylen::core::LifetimeSource lifetime;
    };

    // A native object with a vector alone.
    class Buoy final {
      public:
        static void describe(haylen::core::TypeBuilder<Buoy>& type) {
            type.name("TestBuoy");
            type.field<&Buoy::place>("place", {.flags = {.inspect = true}});
        }

        haylen::math::Vec2 place{1.0F, 2.0F};
        haylen::core::LifetimeSource lifetime;
    };

    InspectorWindowTest() : test::LuaUiFixture({{"haylen.json", R"({"name": "Inspector", "identifier": "com.haylen.app.inspector", "debug": {"console": true}})"}}) {}

    [[nodiscard]] haylen::ui::Gui& getWindow() {
        const std::shared_ptr<haylen::ui::Gui> gui = getEngine().getService<haylen::debug::DebugPlugin>().findWindow(haylen::debug::InspectorWindow::kTitle);
        if (!gui) {
            throw std::logic_error("The inspector window is not open.");
        }

        return *gui;
    }

    // The row of the table of values that shows the value at the path, such as `watched.values`, once the table scrolled to it and the rows that make room for the new ones came to rest.
    [[nodiscard]] haylen::math::Rect2D getRow(std::string_view path) {
        haylen::ui::Collection& table = getWindow().getCollection("values");
        for (std::size_t index = 0; index < table.getCount(); ++index) {
            if (table.getSource()->getId(index) != path) {
                continue;
            }

            table.scrollTo(index, {.align = haylen::ui::Collection::ScrollAlign::Nearest, .offset = 0.0F, .animated = false});
            frames(40);
            const haylen::ui::CollectionCell* cell = table.findCell(index);
            if (cell == nullptr) {
                throw std::logic_error("The row of \"" + std::string(path) + "\" shows no cell.");
            }

            return cell->getRoot().getBounds();
        }

        throw std::logic_error("The table of values has no row of \"" + std::string(path) + "\".");
    }

    // Selects the row of the path with a click beside its arrow.
    void select(std::string_view path) {
        const haylen::math::Rect2D row = getRow(path);
        click({row.getRight() - 20.0F, row.getCenter().y});
        frames(2);
    }

    // Opens the row of the path with a click on its arrow, which the depth of the row indents.
    void open(std::string_view path, std::size_t depth) {
        const haylen::math::Rect2D row = getRow(path);
        const float indent = haylen::ui::Theme::debug().getMetric(haylen::ui::Theme::Metric::IconSize);
        click({row.x + indent * (static_cast<float>(depth) + 0.5F), row.getCenter().y});
        frames(2);
    }

    // The last number field inside a node, such as the one of the last axis of a vector.
    [[nodiscard]] static const haylen::ui::Component* findNumberField(const haylen::ui::Component& node) {
        for (const std::unique_ptr<haylen::ui::Component>& child : node.getChildren() | std::views::reverse) {
            if (const haylen::ui::Component* found = findNumberField(*child)) {
                return found;
            }
        }

        return node.getKind() == "numberField" ? &node : nullptr;
    }

    // Types a text in front of the last number of a field of the selected value, between the buttons that step it, which Enter submits.
    void edit(std::string_view field, std::u32string_view text) {
        const haylen::ui::Collection& fields = getWindow().getCollection("fields");
        for (std::size_t index = 0; index < fields.getCount(); ++index) {
            const haylen::ui::CollectionCell* cell = fields.getSource()->getId(index) == field ? fields.findCell(index) : nullptr;
            if (cell == nullptr) {
                continue;
            }

            const haylen::ui::Component* number = findNumberField(cell->getRoot());
            if (number == nullptr) {
                break;
            }

            click(number->getBounds().getCenter());
            key(haylen::input::Key::Home);
            type(text);
            key(haylen::input::Key::Enter);
            frames(2);
            return;
        }

        throw std::logic_error("The editor of the selected value shows no number field \"" + std::string(field) + "\".");
    }

    [[nodiscard]] std::string readStatus() {
        const std::optional<haylen::core::Json> status = getWindow().getProperties("status");
        return status.has_value() ? status->at("text").get<std::string>() : std::string();
    }
};

// A finger moves the window by its title bar, a finger that drags its body leaves it in place, and the window stays inside the safe area.
TEST_F(InspectorWindowTest, FollowsAFingerAndStaysInsideTheSafeArea) {
    getFixture().runLua("values = {} for index = 1, 80 do values['value' .. index] = index end require('haylen.debug').watch('values', values) require('haylen.scene').push({}) require('haylen.debug').setInspectorVisible(true)");
    frames(2);
    const haylen::math::Rect2D safe = getUi().getBackend().getSafeRect();
    const haylen::math::Rect2D start = getBounds(getWindow(), haylen::debug::WindowFrame::kWindowId);
    EXPECT_LE(start.getRight(), safe.getRight());
    EXPECT_GE(start.y, safe.y);

    const float title = haylen::ui::Theme::debug().getMetric(haylen::ui::Theme::Metric::WindowTitleHeight);
    const haylen::math::Vec2 grip{start.x + 40.0F, start.y + title * 0.5F};
    swipe(grip, grip + haylen::math::Vec2{-200.0F, 30.0F});
    const haylen::math::Rect2D moved = getBounds(getWindow(), haylen::debug::WindowFrame::kWindowId);
    EXPECT_NEAR(moved.x, start.x - 200.0F, 1.0F);
    EXPECT_NEAR(moved.y, start.y + 30.0F, 1.0F);

    const haylen::math::Vec2 body{moved.x + 80.0F, moved.getBottom() - 40.0F};
    swipe(body, body + haylen::math::Vec2{-60.0F, -80.0F});
    EXPECT_EQ(getBounds(getWindow(), haylen::debug::WindowFrame::kWindowId).getMin(), moved.getMin());

    const haylen::math::Vec2 dragged{moved.x + 40.0F, moved.y + title * 0.5F};
    swipe(dragged, dragged + haylen::math::Vec2{4000.0F, 4000.0F});
    const haylen::math::Rect2D kept = getBounds(getWindow(), haylen::debug::WindowFrame::kWindowId);
    EXPECT_LE(kept.getRight(), safe.getRight() + 0.5F);
    EXPECT_LE(kept.y + title, safe.getBottom() + 0.5F);
}

// The inspector lists the values again into the storage it keeps, so frames that refresh the same open rows allocate no more than frames without the window.
TEST_F(InspectorWindowTest, RefreshesTheSameRowsWithoutAllocating) {
    getFixture().runLua("values = {flag = true, title = 'A title that is longer than a short string'} for index = 1, 80 do values['a value whose name is longer than a short string ' .. index] = index * 0.5 end require('haylen.debug').watch('values', values) require('haylen.scene').push({})");
    // clang-format off
    const auto measure = [this] {
        frames(5);
        const test::AllocationTracker tracker;
        for (int frame = 0; frame < 10; ++frame) {
            getFixture().frames(1, haylen::debug::InspectorWindow::kRefreshSeconds);
        }
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t quiet = measure();

    getFixture().runLua("require('haylen.debug').setInspectorVisible(true)");
    frames(2);
    open("watched", 0);
    open("watched.values", 1);
    ASSERT_GT(getWindow().getCollection("values").getCount(), 80U) << "The watched values show their rows.";

    EXPECT_EQ(measure(), quiet);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// The editor shows the fields of the value that holds the selected row, each in the editor of its type, and an edit of a field sets it in the app and says what it changed in place of the hint.
TEST_F(InspectorWindowTest, SetsTheFieldsOfTheSelectedValueAndSaysWhatAnEditChanged) {
    getFixture().runLua("values = {speed = 2, name = 'Boat', nested = {}} require('haylen.debug').watch('values', values) require('haylen.scene').push({}) require('haylen.debug').setInspectorVisible(true)");
    frames(2);
    EXPECT_EQ(readStatus(), haylen::debug::InspectorWindow::kHint);

    open("watched", 0);
    open("watched.values", 1);
    select("watched.values.speed");
    const std::optional<haylen::core::Json> fields = getWindow().getProperties("fields");
    ASSERT_TRUE(fields.has_value());
    const haylen::core::Json& properties = fields->at("properties");
    ASSERT_EQ(properties.size(), 2U) << "The table of the nested values has no editor.";
    EXPECT_EQ(properties[0].at("label"), "name");
    EXPECT_EQ(properties[0].at("type"), "string");
    EXPECT_EQ(properties[1].at("label"), "speed");
    EXPECT_EQ(properties[1].at("type"), "number");
    EXPECT_EQ(fields->at("values").at("1"), 2.0);

    edit("1", U"5");
    EXPECT_EQ(readStatus(), "Set \"watched.values.speed\" to 52.");
    EXPECT_EQ(getFixture().lua("return values.speed"), "52");
}

// Every value of a table shows in a row of its own, also when their keys read the same, such as two tables or the keys `1` and `"1"`, or when a key holds the dot that joins a path.
TEST_F(InspectorWindowTest, ShowsTheValuesWhoseKeysReadTheSame) {
    getFixture().runLua("values = {[{}] = {}, [{}] = {}, [1] = 'one', ['1'] = 'text', ['a.b'] = 2, a = {b = 3}} require('haylen.debug').watch('values', values) require('haylen.scene').push({}) require('haylen.debug').setInspectorVisible(true)");
    frames(2);
    open("watched", 0);
    const std::size_t count = getWindow().getCollection("values").getCount();
    open("watched.values", 1);
    EXPECT_EQ(getWindow().getCollection("values").getCount(), count + 6);

    // The path of the whole number `1` names the text key, so the editor shows both values and changes only the one of the text key.
    select("watched.values.a");
    const std::optional<haylen::core::Json> fields = getWindow().getProperties("fields");
    ASSERT_TRUE(fields.has_value());
    const haylen::core::Json& properties = fields->at("properties");
    ASSERT_EQ(properties.size(), 3U) << "The tables have no editor.";
    for (std::size_t index = 0; index < 2; ++index) {
        EXPECT_EQ(properties[index].at("label"), "1");
        EXPECT_EQ(properties[index].at("readOnly"), fields->at("values").at(std::to_string(index)) == "one");
    }

    EXPECT_NE(properties[0].at("readOnly"), properties[1].at("readOnly"));
    EXPECT_EQ(properties[2].at("label"), "a.b");

    open("watched.values.a", 2);
    EXPECT_EQ(getWindow().getCollection("values").getCount(), count + 7);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// The editor shows the fields of a native object without a group first and then under the title of each group, with the hint, the range and the unit of each property, and an enum as a choice of the names of its values.
TEST_F(InspectorWindowTest, ShowsTheGroupsHintsRangesAndChoicesOfTheFieldsOfNativeObjects) {
    Probe probe;
    getEngine().getTypes().add<Probe>();
    getEngine().getService<haylen::debug::DebugPlugin>().watch("probe", probe, probe.lifetime.getLifetime());
    getFixture().runLua("require('haylen.scene').push({}) require('haylen.debug').setInspectorVisible(true)");
    frames(2);

    open("objects", 0);
    open("objects.probe", 1);
    select("objects.probe.speed");
    const std::optional<haylen::core::Json> fields = getWindow().getProperties("fields");
    ASSERT_TRUE(fields.has_value());

    // clang-format off
    const haylen::core::Json expected = haylen::core::Json::parse(R"([
        {"name": "0", "type": "choice", "label": "mode", "readOnly": false, "choices": ["inherit", "pausable", "whenPaused", "always", "disabled"]},
        {"name": "1", "type": "number", "label": "speed", "readOnly": false, "group": "Motion", "hint": "How fast the probe moves.", "min": 0.0, "max": 10.0, "step": 0.5, "unit": "meters per second"},
        {"name": "2", "type": "number", "label": "turn", "readOnly": false, "group": "Motion"},
        {"name": "3", "type": "string", "label": "title", "readOnly": false, "group": "Look"}
    ])");
    // clang-format on
    EXPECT_EQ(fields->at("properties"), expected);
    EXPECT_EQ(fields->at("values").at("0"), "pausable");

    const haylen::ui::Collection& editor = getWindow().getCollection("fields");
    ASSERT_EQ(editor.getCount(), 6U) << "The title of each group stands before its fields.";
    EXPECT_EQ(editor.getSource()->getId(1), "#group/1");
    EXPECT_EQ(editor.getSource()->getId(4), "#group/3");
}

// A vector of a native object edits number by number in the field of each axis, and the other numbers stay as they are.
TEST_F(InspectorWindowTest, EditsOneNumberOfAVectorOfANativeObject) {
    Buoy buoy;
    getEngine().getTypes().add<Buoy>();
    getEngine().getService<haylen::debug::DebugPlugin>().watch("buoy", buoy, buoy.lifetime.getLifetime());
    getFixture().runLua("require('haylen.scene').push({}) require('haylen.debug').setInspectorVisible(true)");
    frames(2);

    open("objects", 0);
    open("objects.buoy", 1);
    select("objects.buoy.place");
    const std::optional<haylen::core::Json> fields = getWindow().getProperties("fields");
    ASSERT_TRUE(fields.has_value());
    EXPECT_EQ(fields->at("values").at("0"), haylen::core::Json::array({1.0, 2.0}));

    edit("0", U"5");
    EXPECT_EQ(buoy.place, (haylen::math::Vec2{1.0F, 52.0F}));
    EXPECT_EQ(readStatus(), "Set \"objects.buoy.place\" to (1, 52).");
}

} // namespace haylen::lua::debug
