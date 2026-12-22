#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class TreeTableTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A folder of two files above a folder without any, in columns of a name and a size.
    // clang-format off
    static constexpr const char* kTree = R"({"kind": "treeTable", "id": "files", "width": 400, "height": 600, "columns": [{"key": "name", "text": "Name"}, {"key": "size", "text": "Size", "width": 100, "align": "end"}], "items": [
        {"id": "docs", "name": "Docs", "size": 3, "children": [{"id": "a", "name": "Alpha", "size": 1}, {"id": "b", "name": "Beta", "size": 2}]},
        {"id": "music", "name": "Music", "size": 0}
    ]})";
    // clang-format on

    std::shared_ptr<Gui> mountTree(const std::string& tree = kTree) {
        auto gui = mount(R"({"kind": "column", "children": [)" + tree + "]}");
        frames(3);
        return gui;
    }

    [[nodiscard]] static std::vector<std::string> getRows(const Collection& tree) {
        std::vector<std::string> rows;
        for (std::size_t index = 0; index < tree.getCount(); ++index) {
            rows.emplace_back(tree.getSource()->getId(index));
        }

        return rows;
    }

    [[nodiscard]] static math::Rect2D getRow(const Collection& tree, std::size_t index) {
        const CollectionCell* cell = tree.findCell(index);
        if (cell == nullptr) {
            throw std::logic_error("The row " + std::to_string(index) + " has no cell.");
        }

        return cell->getRoot().getBounds();
    }

    [[nodiscard]] std::string problem(const std::string& tree) {
        try {
            static_cast<void>(getUi().createGui(core::Json::parse(tree)));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

TEST_F(TreeTableTest, ShowsTheOpenItemsAsRows) {
    auto gui = mountTree();
    Collection& tree = gui->getCollection("files");
    EXPECT_EQ(getRows(tree), (std::vector<std::string>{"docs", "music"}));

    gui->set("files", {{"expanded", core::Json::array({"docs"})}});
    frames(2);
    EXPECT_EQ(getRows(tree), (std::vector<std::string>{"docs", "a", "b", "music"}));
    EXPECT_NEAR(findDrawnText(getUi(), "Alpha").origin.x - findDrawnText(getUi(), "Docs").origin.x, getMetric(Theme::Metric::IconSize), 0.5F);
}

TEST_F(TreeTableTest, OpensARowFromItsArrowAndSelectsItFromTheRest) {
    auto gui = mountTree(R"({"kind": "treeTable", "id": "files", "width": 400, "height": 600, "selection": "single", "columns": [{"key": "name", "text": "Name"}], "items": [{"id": "docs", "name": "Docs", "children": [{"id": "a", "name": "Alpha"}]}]})");
    Collection& tree = gui->getCollection("files");
    const math::Rect2D row = getRow(tree, 0);
    const float indent = getMetric(Theme::Metric::IconSize);

    click({row.x + indent * 0.5F, row.getCenter().y});
    frames(2);
    EXPECT_EQ(findLastEvent("toggle").value, (core::Json{{"item", "docs"}, {"expanded", true}}));
    EXPECT_EQ(getRows(tree), (std::vector<std::string>{"docs", "a"}));
    const std::optional<core::Json> properties = gui->getProperties("files");
    ASSERT_TRUE(properties.has_value());
    EXPECT_EQ(properties->at("expanded"), core::Json::array({"docs"}));

    // The rest of a row selects it, by its place among the rows that show.
    click({row.getRight() - 20.0F, getRow(tree, 1).getCenter().y});
    frames();
    EXPECT_EQ(findLastEvent("select").value.at("item"), "a");
    EXPECT_EQ(findLastEvent("select").value.at("index"), 2);
}

TEST_F(TreeTableTest, RightOpensAndLeftClosesTheFocusedRow) {
    auto gui = mountTree();
    Collection& tree = gui->getCollection("files");
    tree.focusItem(0);
    frames(3);
    key(input::Key::Left);
    frames();
    ASSERT_EQ(getFocusedItem(), "docs");

    key(input::Key::Right);
    frames(2);
    EXPECT_EQ(getRows(tree), (std::vector<std::string>{"docs", "a", "b", "music"}));
    EXPECT_EQ(findLastEvent("toggle").value.at("expanded"), true);

    key(input::Key::Left);
    frames(2);
    EXPECT_EQ(getRows(tree), (std::vector<std::string>{"docs", "music"}));
    EXPECT_EQ(findLastEvent("toggle").value.at("expanded"), false);
}

TEST_F(TreeTableTest, AsksOnceForTheChildrenOfAnOpenItemThatHasThemElsewhere) {
    auto gui = mountTree(R"({"kind": "treeTable", "id": "files", "width": 400, "height": 600, "columns": [{"key": "name", "text": "Name"}], "items": [{"id": "remote", "name": "Remote", "hasChildren": true}]})");
    Collection& tree = gui->getCollection("files");
    EXPECT_EQ(getRows(tree), (std::vector<std::string>{"remote"}));
    EXPECT_EQ(std::ranges::count(getEventNames(), "files:load"), 0);

    // An open item without its children shows a loading row under it and asks for them once, however many frames it waits.
    gui->set("files", {{"expanded", core::Json::array({"remote"})}});
    frames(5);
    EXPECT_EQ(getRows(tree), (std::vector<std::string>{"remote", "#loading/remote"}));
    EXPECT_EQ(findLastEvent("load").value, (core::Json{{"item", "remote"}}));
    EXPECT_EQ(std::ranges::count(getEventNames(), "files:load"), 1);

    // A press on the loading row selects nothing.
    clearEvents();
    click(getRow(tree, 1).getCenter());
    frames();
    EXPECT_EQ(std::ranges::count(getEventNames(), "files:select"), 0);

    gui->set("files", {{"items", core::Json::parse(R"([{"id": "remote", "name": "Remote", "children": [{"id": "r1", "name": "One"}]}])")}});
    frames(2);
    EXPECT_EQ(getRows(tree), (std::vector<std::string>{"remote", "r1"}));
    EXPECT_EQ(std::ranges::count(getEventNames(), "files:load"), 0);
}

TEST_F(TreeTableTest, TakesNoListOfItemsFromTheApp) {
    auto gui = mountTree();
    try {
        gui->getCollection("files").setSource(std::make_shared<CollectionItems>());
        FAIL() << "The tree table took a list of items.";
    } catch (const std::logic_error& error) {
        EXPECT_STREQ(error.what(), "The \"treeTable\" \"files\" shows the items of its property \"items\", so it takes no list or pages of items.");
    }
}

TEST_F(TreeTableTest, AllocatesNothingWhileIdle) {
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

    core::Json children = core::Json::array();
    for (int index = 0; index < 1000; ++index) {
        children.push_back({{"id", "f" + std::to_string(index)}, {"name", "File " + std::to_string(index)}, {"size", index}});
    }

    core::Json root{{"id", "root"}, {"name", "Root"}};
    root["children"] = std::move(children);
    core::Json tree = core::Json::parse(kTree);
    tree["items"] = core::Json::array();
    tree["items"].push_back(std::move(root));
    tree["expanded"] = core::Json::array({"root"});
    auto gui = mountTree(tree.dump());
    EXPECT_EQ(measure(), without);
}

TEST_F(TreeTableTest, ReportsProblemsOfTheItems) {
    const std::string columns = R"("columns": [{"key": "name"}])";
    EXPECT_EQ(problem(R"({"kind": "treeTable", )" + columns + R"(, "items": [{"name": "Docs"}]})"), "The property \"items\" of a \"treeTable\" must hold objects with a non-empty string id.");
    EXPECT_EQ(problem(R"({"kind": "treeTable", )" + columns + R"(, "items": [{"id": "a", "children": [{"id": "a"}]}]})"), "The property \"items\" of a \"treeTable\" uses the item id \"a\" more than once.");
    EXPECT_EQ(problem(R"({"kind": "treeTable", )" + columns + R"(, "items": [{"id": "a", "children": 3}]})"), "The property \"items\" of a \"treeTable\" gives the item \"a\" children that are not a list of items.");
    EXPECT_EQ(problem(R"({"kind": "treeTable", )" + columns + R"(, "items": [{"id": "a", "#indent": 3}]})"), "The property \"items\" of a \"treeTable\" gives the item \"a\" the field \"#indent\", but fields that start with \"#\" belong to the engine.");
    EXPECT_EQ(problem(R"({"kind": "treeTable", )" + columns + R"(, "expanded": "a"})"), "The property \"expanded\" of a \"treeTable\" must be a list of item ids.");
    EXPECT_EQ(problem(R"({"kind": "treeTable", "columns": [{"key": "name", "sortable": true}]})"), "Unknown key \"sortable\" in \"treeTable.columns\".");
    EXPECT_EQ(problem(R"({"kind": "treeTable", )" + columns + R"(, "items": [{"id": "a", "hasChildren": 1}]})"), "The property \"items\" of a \"treeTable\" gives the item \"a\" a \"hasChildren\" that is not a boolean.");
    EXPECT_EQ(problem(R"({"kind": "treeTable", )" + columns + R"(, "items": [{"id": "#a"}]})"), "The property \"items\" of a \"treeTable\" uses the item id \"#a\", but ids that start with \"#\" belong to the engine.");
}

} // namespace haylen::ui
