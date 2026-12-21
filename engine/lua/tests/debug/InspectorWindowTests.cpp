#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "debug/DebugWindowFrame.hpp"
#include "debug/InspectorWindow.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/UiPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::debug {

class InspectorWindowTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    InspectorWindowTest() : test::LuaUiFixture({{"haylen.json", R"({"name": "Inspector", "identifier": "com.haylen.app.inspector", "debug": {"console": true}})"}}) {}

    [[nodiscard]] haylen::ui::Gui& getWindow() {
        const std::shared_ptr<haylen::ui::Gui> gui = getEngine().getService<haylen::debug::DebugPlugin>().findWindow(haylen::debug::InspectorWindow::kTitle);
        if (!gui) {
            throw std::logic_error("The inspector window is not open.");
        }

        return *gui;
    }

    // The row of the table of values that shows the value at the path, such as `watched.values`.
    [[nodiscard]] haylen::math::Rect getRow(std::string_view path) {
        const haylen::ui::Collection& table = getWindow().getCollection("values");
        for (std::size_t index = 0; index < table.getCount(); ++index) {
            if (table.getSource()->getId(index) != path) {
                continue;
            }

            const haylen::ui::CollectionCell* cell = table.findCell(index);
            if (cell == nullptr) {
                throw std::logic_error("The row of \"" + std::string(path) + "\" shows no cell.");
            }

            return cell->getRoot().getBounds();
        }

        throw std::logic_error("The table of values has no row of \"" + std::string(path) + "\".");
    }

    // Opens the row of the path with a click on its arrow, which the depth of the row indents.
    void open(std::string_view path, std::size_t depth) {
        const haylen::math::Rect row = getRow(path);
        const float indent = haylen::ui::Theme::debug().getMetric(haylen::ui::Theme::Metric::IconSize);
        click({row.x + indent * (static_cast<float>(depth) + 0.5F), row.getCenter().y});
        frames(2);
    }

    // Types a text at the end of the field of the selected value, which Enter submits.
    void edit(std::u32string_view text) {
        const haylen::math::Rect field = getBounds(getWindow(), "editText");
        click({field.getRight() - 8.0F, field.getCenter().y});
        type(text);
        key(haylen::input::Key::Enter);
        frames(2);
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
    const haylen::math::Rect safe = getUi().getBackend().getSafeRect();
    const haylen::math::Rect start = getBounds(getWindow(), haylen::debug::DebugWindowFrame::kWindowId);
    EXPECT_LE(start.getRight(), safe.getRight());
    EXPECT_GE(start.y, safe.y);

    const float title = haylen::ui::Theme::debug().getMetric(haylen::ui::Theme::Metric::WindowTitleHeight);
    const haylen::math::Vec2 grip{start.x + 40.0F, start.y + title * 0.5F};
    swipe(grip, grip + haylen::math::Vec2{-200.0F, 30.0F});
    const haylen::math::Rect moved = getBounds(getWindow(), haylen::debug::DebugWindowFrame::kWindowId);
    EXPECT_NEAR(moved.x, start.x - 200.0F, 1.0F);
    EXPECT_NEAR(moved.y, start.y + 30.0F, 1.0F);

    const haylen::math::Vec2 body{moved.x + 80.0F, moved.getBottom() - 40.0F};
    swipe(body, body + haylen::math::Vec2{-60.0F, -80.0F});
    EXPECT_EQ(getBounds(getWindow(), haylen::debug::DebugWindowFrame::kWindowId).getMin(), moved.getMin());

    const haylen::math::Vec2 dragged{moved.x + 40.0F, moved.y + title * 0.5F};
    swipe(dragged, dragged + haylen::math::Vec2{4000.0F, 4000.0F});
    const haylen::math::Rect kept = getBounds(getWindow(), haylen::debug::DebugWindowFrame::kWindowId);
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

// An edit in the field of a selected value says what it changed in place of the hint, and a text that the setter refuses says why.
TEST_F(InspectorWindowTest, TellsWhatAnEditChangedOrWhyItFailed) {
    getFixture().runLua("values = {speed = 2} require('haylen.debug').watch('values', values) require('haylen.scene').push({}) require('haylen.debug').setInspectorVisible(true)");
    frames(2);
    EXPECT_EQ(readStatus(), haylen::debug::InspectorWindow::kHint);

    open("watched", 0);
    open("watched.values", 1);
    const haylen::math::Rect speed = getRow("watched.values.speed");
    click({speed.getRight() - 20.0F, speed.getCenter().y});
    edit(U"5");
    EXPECT_EQ(readStatus(), "Set \"watched.values.speed\" to 25.");
    EXPECT_EQ(getFixture().lua("return values.speed"), "25");

    edit(U"x");
    EXPECT_EQ(readStatus(), "The value at \"watched.values.speed\" is a number, and \"25x\" is not one.");
    EXPECT_EQ(getFixture().lua("return values.speed"), "25");
}

} // namespace haylen::lua::debug
