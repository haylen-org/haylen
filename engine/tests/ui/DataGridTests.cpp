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
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class DataGridTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A grid 400 units wide whose column `size` keeps 100 units, while `name` and `kind` share the rest, so the columns run from 0, 150 and 250.
    static constexpr const char* kGrid = R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "cacheAhead": 0, "cacheBehind": 0, "selection": "single", "columns": [{"key": "name", "text": "Name"}, {"key": "size", "text": "Size", "width": 100, "align": "end"}, {"key": "kind", "text": "Kind", "sortable": false}]})";

    std::shared_ptr<Gui> mountGrid(const std::string& grid = kGrid) {
        return mount(R"({"kind": "column", "children": [)" + grid + "]}");
    }

    std::shared_ptr<CollectionItems> show(Collection& grid, std::size_t count) {
        std::vector<CollectionItems::Item> rows(count);
        for (std::size_t index = 0; index < count; ++index) {
            const std::string number = std::to_string(index + 1);
            rows[index] = {.id = "f" + number, .type = {}, .fields = {{"name", "File " + number}, {"size", index + 1}, {"kind", "Text"}, {"a", "A" + number}, {"b", "B" + number}, {"done", false}}};
        }

        auto source = std::make_shared<CollectionItems>();
        source->assign(std::move(rows));
        grid.setSource(source);
        frames(3);
        return source;
    }

    // The middle of the title of a column, whose band takes three quarters of a row.
    [[nodiscard]] math::Vec2 getTitle(const Gui& gui, float x) {
        const math::Rect2D grid = getBounds(gui, "grid");
        return {grid.x + x, grid.y + getMetric(Theme::Metric::ListRowHeight) * 0.375F};
    }

    // The middle of a column of a row, from the left of the grid.
    [[nodiscard]] math::Vec2 getCell(const Gui& gui, Collection& grid, std::size_t index, float x) {
        const CollectionCell* cell = grid.findCell(index);
        EXPECT_NE(cell, nullptr);
        return {getBounds(gui, "grid").x + x, cell == nullptr ? 0.0F : cell->getRoot().getBounds().getCenter().y};
    }

    [[nodiscard]] core::Json getProperty(const Gui& gui, const std::string& name) {
        const std::optional<core::Json> properties = gui.getProperties("grid");
        EXPECT_TRUE(properties.has_value());
        return properties ? properties->at(name) : core::Json();
    }

    [[nodiscard]] std::string problem(const std::string& grid) {
        try {
            static_cast<void>(getUi().createGui(core::Json::parse(grid)));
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

// A title ends where the cells of its column end, sorted or not, and sorting by a column that holds its title keeps the title whole beside the arrow.
TEST_F(DataGridTest, KeepsATitleWholeAtTheEdgeOfItsCells) {
    for (const text::Direction direction : {text::Direction::LeftToRight, text::Direction::RightToLeft}) {
        getUi().setDirection(direction);
        auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "columns": [{"key": "name", "text": "Name"}, {"key": "size", "text": "Days", "type": "number", "width": 90}]})");
        auto source = std::make_shared<CollectionItems>();
        source->assign({{.id = "a", .fields = {{"name", "File"}, {"size", 38}}}});
        gui->getCollection("grid").setSource(source);
        frames(3);

        // clang-format off
        const auto getEdge = [&](std::string_view content) {
            const DrawListPlayer::DrawnText drawn = findDrawnText(getUi(), content);
            return direction == text::Direction::RightToLeft ? drawn.origin.x : drawn.origin.x + drawn.family->layout(drawn.content, drawn.style)->size.x;
        };
        // clang-format on

        const float cells = getEdge("38");
        EXPECT_NEAR(getEdge("Days"), cells, 1.0F);
        gui->set("grid", {{"sortColumn", "size"}});
        frames(2);
        EXPECT_NEAR(getEdge("Days"), cells, 1.0F);
        getUi().unmount(*gui);
    }
}

// The widths of the columns grow with the text, what no longer fits scrolls sideways, and a width that the person drags counts in the units of the app at every text scale.
TEST_F(DataGridTest, GrowsTheWidthsOfItsColumnsWithTheText) {
    auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "columns": [{"key": "name", "text": "Name"}, {"key": "size", "text": "Size", "width": 100, "align": "end"}, {"key": "kind", "text": "Kind", "minWidth": 100}]})");
    Collection& grid = gui->getCollection("grid");
    show(grid, 20);
    wheel(getCell(*gui, grid, 2, 300.0F), 0.0F, -100.0F, true);
    frames(10);
    EXPECT_NEAR(findDrawnText(getUi(), "Kind").origin.x - findDrawnText(getUi(), "Name").origin.x, 250.0F, 0.5F);

    getUi().setTextScale(2.0F);
    frames(3);
    const float kind = findDrawnText(getUi(), "Kind").origin.x;
    EXPECT_GT(kind - findDrawnText(getUi(), "Name").origin.x, 260.0F);
    EXPECT_NEAR(findDrawnText(getUi(), "Text").origin.x, kind, 0.5F);

    const float edge = kind - getUi().getTheme().getLength(Theme::Length::SpaceMedium);
    const float middle = getTitle(*gui, 0.0F).y;
    drag({edge, middle}, {edge + 40.0F, middle});
    frames(3);
    EXPECT_NEAR(findLastEvent("resizeColumn").value.at("width").get<double>(), 120.0, 1.0);
    EXPECT_NEAR(getProperty(*gui, "columns").at(1).at("width").get<double>(), 120.0, 1.0);

    wheel(getCell(*gui, grid, 2, 100.0F), 0.0F, -500.0F, true);
    frames(30);
    EXPECT_LT(findDrawnText(getUi(), "Kind").origin.x, kind);
    getUi().setTextScale(1.0F);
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

TEST_F(DataGridTest, BindsOnlyTheRowsInViewOfTenThousand) {
    auto gui = mountGrid();
    const std::optional<debug::ObjectCounter::Snapshot> before = debug::ObjectCounter::find("UiCell");
    ASSERT_TRUE(before.has_value());
    show(gui->getCollection("grid"), 10000);
    const std::optional<debug::ObjectCounter::Snapshot> after = debug::ObjectCounter::find("UiCell");
    ASSERT_TRUE(after.has_value());
    EXPECT_GT(after->alive, before->alive);
    EXPECT_LE(after->alive - before->alive, 20U);
}

TEST_F(DataGridTest, ScrollsOneHundredThousandRowsWithoutAllocating) {
    // The frames that scroll a grid of a hundred thousand rows through rows it never showed must allocate exactly what the same frames allocate for a GUI without it.
    // clang-format off
    const auto measure = [this](math::Vec2 point) {
        // The wheel of the GUI before ends its gesture once it rests, so the first step starts a gesture over this GUI. The pointer rests on a row, so every cell of the pool draws the highlight under the pointer during the warm-up, which scrolls through more rows than the caches of laid out text of a font hold, so the measured steps lay out their short texts in the entries they evict, which keep room for them.
        frames(30);
        pointer(platform::Event::Type::MouseMove, point);
        frames(5);
        for (int step = 0; step < 240; ++step) {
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

TEST_F(DataGridTest, ScrollsTheColumnsOfTheBodySidewaysWhileThePinnedOnesStay) {
    // clang-format off
    auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "cacheAhead": 0, "cacheBehind": 0, "columns": [{"key": "name", "text": "Name", "width": 160, "pin": "start"},
        {"key": "a", "text": "Alpha", "width": 200}, {"key": "b", "text": "Beta", "width": 200}, {"key": "kind", "text": "Kind", "width": 200}]})");
    // clang-format on
    Collection& grid = gui->getCollection("grid");
    show(grid, 20);
    const float pinned = findDrawnText(getUi(), "File 1").origin.x;
    const float cell = findDrawnText(getUi(), "A1").origin.x;
    const float title = findDrawnText(getUi(), "Alpha").origin.x;

    wheel(getCell(*gui, grid, 2, 300.0F), 0.0F, -100.0F, true);
    frames(30);
    EXPECT_NEAR(findDrawnText(getUi(), "File 1").origin.x, pinned, 0.5F);
    EXPECT_NEAR(cell - findDrawnText(getUi(), "A1").origin.x, 100.0F, 0.5F);
    EXPECT_NEAR(title - findDrawnText(getUi(), "Alpha").origin.x, 100.0F, 0.5F);

    // The body scrolls until its last column ends at the end of the grid, 600 units of columns in 240 units of body.
    wheel(getCell(*gui, grid, 2, 300.0F), 0.0F, -5000.0F, true);
    frames(60);
    EXPECT_NEAR(cell - findDrawnText(getUi(), "B1").origin.x, 160.0F, 0.5F);
}

// The titles of a right-to-left grid continue past its left edge, so they fade there and not beside the pinned column on the right.
TEST_F(DataGridTest, FadesTheTitlesOfARightToLeftGridAlongTheEdgeTheyContinuePast) {
    getUi().setDirection(text::Direction::RightToLeft);
    auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "columns": [{"key": "name", "text": "Name", "width": 160, "pin": "start"}, {"key": "a", "text": "Alpha", "width": 200}, {"key": "b", "text": "Beta", "width": 200}]})");
    show(gui->getCollection("grid"), 5);

    const DrawListPlayer::Drawn drawn = inspect(getUi());
    ASSERT_EQ(drawn.fades.size(), 1U);
    EXPECT_EQ(drawn.fades.front().edges.left, 1.0F);
    EXPECT_EQ(drawn.fades.front().edges.right, 0.0F);
}

TEST_F(DataGridTest, ResizesAndMovesAColumnFromItsTitle) {
    auto gui = mountGrid();
    Collection& grid = gui->getCollection("grid");
    show(grid, 20);

    // The handle at the end of the title of "size" lies on the edge between "size" and "kind".
    drag(getTitle(*gui, 250.0F), getTitle(*gui, 290.0F));
    frames(3);
    EXPECT_EQ(findLastEvent("resizeColumn").value, (core::Json{{"column", "size"}, {"width", 140}}));
    EXPECT_EQ(getProperty(*gui, "columns").at(1).at("width"), 140);
    EXPECT_NEAR(findDrawnText(getUi(), "Kind").origin.x - getBounds(*gui, "grid").x, 270.0F + getUi().getTheme().getLength(Theme::Length::SpaceMedium), 0.5F);

    // A title dragged past the middle of the others lands after them, and a short press still sorts.
    clearEvents();
    drag(getTitle(*gui, 65.0F), getTitle(*gui, 390.0F));
    frames(3);
    EXPECT_EQ(findLastEvent("moveColumn").value, (core::Json{{"column", "name"}, {"index", 3}}));
    EXPECT_EQ(countEvents("grid:sort"), 0U);
    const core::Json columns = getProperty(*gui, "columns");
    EXPECT_EQ(columns.at(0).at("key"), "size");
    EXPECT_EQ(columns.at(2).at("key"), "name");
    const float kind = findDrawnText(getUi(), "Text").origin.x - getBounds(*gui, "grid").x;
    EXPECT_GT(kind, 140.0F);
    EXPECT_LT(kind, 270.0F);
}

TEST_F(DataGridTest, ReportsTheTextOfTheFilterOfAColumn) {
    auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "columns": [{"key": "name", "text": "Name", "filterable": true}, {"key": "kind", "text": "Kind"}]})");
    Collection& grid = gui->getCollection("grid");
    show(grid, 20);
    const float titles = getMetric(Theme::Metric::ListRowHeight) * 0.75F;
    const float filters = getMetric(Theme::Metric::ControlHeight) + getUi().getTheme().getLength(Theme::Length::SpaceSmall);
    const math::Rect2D area = getBounds(*gui, "grid");

    // The filters take a band under the titles, so the rows start under it.
    const CollectionCell* first = grid.findCell(0);
    ASSERT_NE(first, nullptr);
    EXPECT_NEAR(first->getRoot().getBounds().y, area.y + titles + filters, 0.5F);

    click({area.x + 100.0F, area.y + titles + filters * 0.5F});
    frames(2);
    type(U"ab");
    frames(2);
    EXPECT_EQ(findLastEvent("filter").value, (core::Json{{"column", "name"}, {"text", "ab"}}));
    EXPECT_EQ(getProperty(*gui, "filters"), (core::Json{{"name", "ab"}}));
}

TEST_F(DataGridTest, EditsTextNumberChoiceAndCheckCellsInPlace) {
    // clang-format off
    auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "selection": "single", "columns": [{"key": "name", "text": "Name", "editable": true},
        {"key": "size", "text": "Size", "type": "number", "editable": true, "width": 100}, {"key": "kind", "text": "Kind", "type": "choice", "options": ["Text", "Image"], "editable": true, "width": 100},
        {"key": "done", "text": "Done", "type": "check", "editable": true, "width": 50}]})");
    // clang-format on
    Collection& grid = gui->getCollection("grid");
    show(grid, 20);

    // A press on a check cell turns it at once and selects nothing.
    click(getCell(*gui, grid, 0, 375.0F));
    frames();
    const core::Json checked = findLastEvent("edit").value;
    EXPECT_EQ(checked.at("item"), "f1");
    EXPECT_EQ(checked.at("index"), 1);
    EXPECT_EQ(checked.at("column"), "done");
    EXPECT_EQ(checked.at("checked"), true);
    EXPECT_EQ(countEvents("grid:select"), 0U);

    // The first press selects the row and the second edits the cell with its text selected, and return reports the text.
    click(getCell(*gui, grid, 1, 75.0F));
    frames();
    EXPECT_EQ(findLastEvent("select").value.at("index"), 2);
    click(getCell(*gui, grid, 1, 75.0F));
    frames(2);
    type(U"Notes");
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(findLastEvent("edit").value.at("text"), "Notes");

    // A number column reports a number, and one that does not read stays open until escape drops it.
    click(getCell(*gui, grid, 1, 200.0F));
    frames(2);
    type(U"25");
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(findLastEvent("edit").value.at("number"), 25);

    // The keypads of many regions write decimals after a comma.
    click(getCell(*gui, grid, 1, 200.0F));
    frames(2);
    type(U"2,5");
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(findLastEvent("edit").value.at("number"), 2.5);

    const std::size_t edits = countEvents("grid:edit");
    click(getCell(*gui, grid, 1, 200.0F));
    frames(2);
    type(U"a");
    key(input::Key::Enter);
    key(input::Key::Escape);
    frames(2);
    EXPECT_EQ(countEvents("grid:edit"), edits);

    // A choice column opens its options on the cell, and a press on one reports it.
    click(getCell(*gui, grid, 1, 300.0F));
    frames(3);
    click(findDrawnText(getUi(), "Image").origin + math::Vec2{4.0F, 4.0F});
    frames(2);
    EXPECT_EQ(findLastEvent("edit").value.at("text"), "Image");
}

// What a person typed into a cell is never lost as the row scrolls out of the view.
TEST_F(DataGridTest, ReportsAnEditWhoseRowScrollsAway) {
    auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "columns": [{"key": "name", "text": "Name", "editable": true}]})");
    Collection& grid = gui->getCollection("grid");
    show(grid, 500);
    click(getCell(*gui, grid, 1, 75.0F));
    frames(2);
    type(U"Notes");
    frames();
    grid.scrollBy(10000.0, false);
    frames(3);
    ASSERT_EQ(countEvents("grid:edit"), 1U);
    EXPECT_EQ(findLastEvent("edit").value.at("item"), "f2");
    EXPECT_EQ(findLastEvent("edit").value.at("index"), 2);
    EXPECT_EQ(findLastEvent("edit").value.at("text"), "Notes");
}

// An edit belongs to its column wherever the column goes, and ends once the grid no longer holds it.
TEST_F(DataGridTest, FollowsTheEditedColumnWhileTheColumnsChange) {
    auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "columns": [{"key": "name", "text": "Name", "editable": true}, {"key": "a", "text": "Alpha", "editable": true}, {"key": "b", "text": "Beta", "editable": true}]})");
    Collection& grid = gui->getCollection("grid");
    show(grid, 20);
    click(getCell(*gui, grid, 1, 350.0F));
    frames(2);
    gui->set("grid", core::Json::parse(R"({"columns": [{"key": "b", "text": "Beta", "editable": true}, {"key": "name", "text": "Name", "editable": true}, {"key": "a", "text": "Alpha", "editable": true}]})"));
    frames(3);
    type(U"New");
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(findLastEvent("edit").value.at("column"), "b");

    clearEvents();
    click(getCell(*gui, grid, 1, 350.0F));
    frames(2);
    gui->set("grid", core::Json::parse(R"({"columns": [{"key": "name", "text": "Name", "editable": true}]})"));
    frames(3);
    type(U"Lost");
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(countEvents("grid:edit"), 0U);
}

TEST_F(DataGridTest, SelectsSingleCellsAndMovesAlongThemWithTheArrows) {
    auto gui = mountGrid(R"({"kind": "dataGrid", "id": "grid", "width": 400, "height": 600, "selection": "single", "selectionUnit": "cell", "columns": [{"key": "name", "text": "Name"}, {"key": "size", "text": "Size", "width": 100}, {"key": "kind", "text": "Kind"}]})");
    Collection& grid = gui->getCollection("grid");
    show(grid, 20);

    click(getCell(*gui, grid, 0, 200.0F));
    frames();
    EXPECT_EQ(findLastEvent("select").value.at("column"), "size");
    EXPECT_EQ(findLastEvent("select").value.at("index"), 1);
    EXPECT_EQ(getProperty(*gui, "selectedColumn"), "size");

    // After a press the first arrow only shows the ring, and the next one moves it to the next cell.
    key(input::Key::Right);
    key(input::Key::Right);
    key(input::Key::Enter);
    frames();
    EXPECT_EQ(findLastEvent("select").value.at("column"), "kind");
    EXPECT_EQ(getProperty(*gui, "selectedColumn"), "kind");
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
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "pin": "start"}]})"), "The property \"columns\" of a \"dataGrid\" pins the column \"a\", which needs a width.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "width": 9, "pin": "left"}]})"), "The property \"columns\" of a \"dataGrid\" has a \"pin\" other than \"start\" or \"none\".");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "type": "date"}]})"), "The property \"columns\" of a \"dataGrid\" has a \"type\" other than \"text\", \"number\", \"check\" or \"choice\".");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "type": "choice"}]})"), "The property \"columns\" of a \"dataGrid\" gives the choice column \"a\" no options.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "options": ["x"]}]})"), "The property \"columns\" of a \"dataGrid\" gives options to the column \"a\", which is not a choice column.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "editable": 1}]})"), "The property \"columns\" of a \"dataGrid\" gives \"editable\" a value that is not a boolean.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "minWidth": -2}]})"), "The property \"columns\" of a \"dataGrid\" has a minimum width that is not a number from 0 to 10000.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a"}], "filters": {"a": "x"}})"), "The property \"filters\" of a \"dataGrid\" names the column \"a\", which is not a filterable column.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a", "filterable": true}], "filters": {"a": 3}})"), "The property \"filters\" of a \"dataGrid\" gives the column \"a\" a filter that is not a string.");
    EXPECT_EQ(problem(R"({"kind": "dataGrid", "columns": [{"key": "a"}], "selectedColumn": "b"})"), "The property \"selectedColumn\" of a \"dataGrid\" names the column \"b\", which \"columns\" does not hold.");
}

} // namespace haylen::ui
