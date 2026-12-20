#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class DataGridTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A grid 400 units wide whose column `size` keeps 100 units, while `name` and `kind` share the rest, so the columns run from 0, 150 and 250.
    static constexpr const char* kGrid = R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "prefetch": 0, "selection": "single", "columns": [{"key": "name", "text": "Name"}, {"key": "size", "text": "Size", "width": 100, "align": "end"}, {"key": "kind", "text": "Kind", "sortable": false}]})";

    std::shared_ptr<Gui> mountGrid(const std::string& grid = kGrid) {
        return mount(R"({"kind": "column", "children": [)" + grid + "]}");
    }

    std::shared_ptr<CollectionItems> show(Collection& grid, std::size_t count) {
        std::vector<CollectionItems::Item> rows(count);
        for (std::size_t index = 0; index < count; ++index) {
            const std::string number = std::to_string(index + 1);
            rows[index] = {.id = "f" + number, .type = {}, .fields = {{"name", "File " + number}, {"size", index + 1}, {"kind", "Text"}}};
        }

        auto source = std::make_shared<CollectionItems>();
        source->assign(std::move(rows));
        grid.setSource(source);
        frames(3);
        return source;
    }

    // The middle of the title of a column, whose band takes three quarters of a row.
    [[nodiscard]] math::Vec2 getTitle(const Gui& gui, float x) {
        const math::Rect grid = getBounds(gui, "grid");
        return {grid.x + x, grid.y + getMetric(Theme::Metric::ListRowHeight) * 0.375F};
    }

    [[nodiscard]] std::string problem(const std::string& grid) {
        try {
            (void)getUi().createGui(core::Json::parse(grid));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

TEST_F(DataGridTest, LinesUpTheTitlesWithTheCellsOfTheirColumns) {
    auto gui = mountGrid();
    Collection& grid = gui->getCollection("grid");
    show(grid, 20);

    EXPECT_NEAR(findDrawnText(getUi(), "Name").origin.x, findDrawnText(getUi(), "File 1").origin.x, 0.5F);
    EXPECT_NEAR(findDrawnText(getUi(), "Kind").origin.x, findDrawnText(getUi(), "Text").origin.x, 0.5F);
    EXPECT_NEAR(findDrawnText(getUi(), "Kind").origin.x - getBounds(*gui, "grid").x, 250.0F + getUi().getTheme().getLength(Theme::Length::SpaceMedium), 0.5F);

    // The header is a band above the rows, so the first row is the first item.
    const CollectionCell* first = grid.findCell(0);
    ASSERT_NE(first, nullptr);
    EXPECT_NEAR(first->getRoot().getBounds().y, getBounds(*gui, "grid").y + getMetric(Theme::Metric::ListRowHeight) * 0.75F, 0.5F);
}

TEST_F(DataGridTest, KeepsTheTitlesOverTheirCellsBesideTheScrollBar) {
    auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "scrollbar": true, "columns": [{"key": "name", "text": "Name"}, {"key": "kind", "text": "Kind"}]})");
    show(gui->getCollection("grid"), 1000);
    frames(3);
    EXPECT_NEAR(findDrawnText(getUi(), "Kind").origin.x, findDrawnText(getUi(), "Text").origin.x, 0.5F);
    EXPECT_LT(findDrawnText(getUi(), "Kind").origin.x - getBounds(*gui, "grid").x, 200.0F + getUi().getTheme().getLength(Theme::Length::SpaceMedium));
}

TEST_F(DataGridTest, ReportsTheSortThatAPressOnASortableTitleAsks) {
    auto gui = mountGrid();
    Collection& grid = gui->getCollection("grid");
    show(grid, 20);

    click(getTitle(*gui, 200.0F));
    frames();
    EXPECT_EQ(findLastEvent("sort").value, (core::Json{{"column", "size"}, {"descending", false}}));

    gui->set("grid", {{"sortColumn", "size"}});
    clearEvents();
    click(getTitle(*gui, 200.0F));
    frames();
    EXPECT_EQ(findLastEvent("sort").value, (core::Json{{"column", "size"}, {"descending", true}}));

    // A title that does not sort takes no press, and a row reports its index among the rows.
    clearEvents();
    click(getTitle(*gui, 300.0F));
    frames();
    EXPECT_TRUE(getEventNames().empty());

    const CollectionCell* second = grid.findCell(1);
    ASSERT_NE(second, nullptr);
    click(second->getRoot().getBounds().getCenter());
    frames();
    EXPECT_EQ(findLastEvent("select").value.at("index"), 2);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "f2");
}

TEST_F(DataGridTest, BindsOnlyTheRowsInViewOfOneHundredThousand) {
    auto gui = mountGrid();
    const std::optional<debug::ObjectCounter::Snapshot> before = debug::ObjectCounter::find("UiCell");
    ASSERT_TRUE(before.has_value());
    show(gui->getCollection("grid"), 100000);
    const std::optional<debug::ObjectCounter::Snapshot> after = debug::ObjectCounter::find("UiCell");
    ASSERT_TRUE(after.has_value());
    EXPECT_LE(after->alive - before->alive, 20U);
}

TEST_F(DataGridTest, AllocatesNothingWhileIdle) {
    // The frames of a GUI with a grid of a hundred thousand rows that draws nothing new must allocate exactly what the frames of the same GUI without it allocate.
    // clang-format off
    const auto measure = [this] {
        frames(10);
        const test::AllocationTracker tracker;
        frames(30);
        return tracker.getTotal();
    };
    // clang-format on
    auto plain = mount(R"({"kind": "column", "children": [{"kind": "spacer", "height": 600}]})");
    const std::size_t without = measure();
    getUi().unmount(*plain);

    auto gui = mountGrid();
    show(gui->getCollection("grid"), 100000);
    EXPECT_EQ(measure(), without);
}

TEST_F(DataGridTest, ScrollsOneHundredThousandRowsWithoutAllocating) {
    // The frames that scroll a grid of a hundred thousand rows through rows it never showed must allocate exactly what the same frames allocate for a GUI without it.
    // clang-format off
    const auto measure = [this](math::Vec2 point) {
        // The wheel of the GUI before ends its gesture once it rests, so the first step starts a gesture over this GUI. The pointer rests on a row and the warm-up scrolls as far as the measure, so every cell of the pool already drew the highlight under the pointer that the measured steps draw.
        frames(30);
        pointer(platform::Event::Type::MouseMove, point);
        frames(5);
        for (int step = 0; step < 60; ++step) {
            wheel(point, -60.0F, 0.0F, true);
        }

        frames(10);
        const test::AllocationTracker tracker;
        for (int step = 0; step < 60; ++step) {
            wheel(point, -60.0F, 0.0F, true);
        }

        return tracker.getTotal();
    };
    // clang-format on
    auto plain = mount(R"({"kind": "column", "children": [{"kind": "spacer", "id": "grid", "width": 400, "height": 600}]})");
    const std::size_t without = measure(getBounds(*plain, "grid").getCenter());
    getUi().unmount(*plain);

    auto gui = mountGrid();
    Collection& grid = gui->getCollection("grid");
    show(grid, 100000);
    stopRecording();
    EXPECT_EQ(measure(grid.getBounds().getCenter()), without);
    EXPECT_GT(grid.getScrollOffset(), 4000.0);
}

TEST_F(DataGridTest, ReportsProblemsOfTheColumnsAndTheSort) {
    EXPECT_EQ(problem(R"({"kind": "dataGrid"})"), "The property \"columns\" of a \"dataGrid\" must hold at least one column.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"text": "Name"}]})"), "The property \"columns\" of a \"dataGrid\" must hold objects with a non-empty string key.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a"}, {"key": "a"}]})"), "The property \"columns\" of a \"dataGrid\" uses the key \"a\" more than once.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "#indent"}]})"), "The property \"columns\" of a \"dataGrid\" uses the key \"#indent\", but keys that start with \"#\" belong to the engine.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "width": -1}]})"), "The property \"columns\" of a \"dataGrid\" has a width that is not a number from 0 to 10000.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "align": "left"}]})"), "The property \"columns\" of a \"dataGrid\" has an \"align\" other than \"start\", \"center\" or \"end\".");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a"}], "sortColumn": "b"})"), "The property \"sortColumn\" of a \"dataGrid\" names the column \"b\", which \"columns\" does not hold.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "size": 3}]})"), "Unknown key \"size\" in \"dataGrid.columns\".");
}

} // namespace haylen::ui
