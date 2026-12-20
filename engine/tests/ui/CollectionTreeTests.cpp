#include <gtest/gtest.h>

#include <span>
#include <string>
#include <utility>
#include <vector>

#include "ui/components/collections/CollectionTree.hpp"

namespace haylen::ui {

class CollectionTreeTest : public ::testing::Test {
  protected:
    // A folder `docs` with two files, a folder `media` whose children load, and a file at the top.
    static std::vector<CollectionTree::Item> makeItems() {
        std::vector<CollectionTree::Item> docs{{.id = "guide"}, {.id = "notes"}};
        return {{.id = "docs", .children = std::move(docs)}, {.id = "media", .loads = true}, {.id = "readme"}};
    }

    // The rows as `id:depth`, with `+` after an open parent, `-` after a closed one and `~` for the row of children that load.
    [[nodiscard]] std::vector<std::string> describeRows() const {
        std::vector<std::string> described;
        for (const CollectionTree::Row& row : tree.getRows()) {
            std::string mark;
            if (row.loading) {
                mark = "~";
            } else if (row.parent) {
                mark = row.open ? "+" : "-";
            }

            described.push_back(row.item->id + ":" + std::to_string(row.depth) + mark);
        }

        return described;
    }

    [[nodiscard]] std::vector<std::string> takeLoads() {
        const std::span<const std::string> loads = tree.takeLoads();
        return {loads.begin(), loads.end()};
    }

    CollectionTree tree;
};

TEST_F(CollectionTreeTest, ListsTheRowsOfTheOpenBranches) {
    tree.setItems(makeItems());
    EXPECT_TRUE(tree.refresh());
    EXPECT_EQ(describeRows(), (std::vector<std::string>{"docs:0-", "media:0-", "readme:0"}));
    EXPECT_FALSE(tree.refresh());

    EXPECT_TRUE(tree.toggle("docs"));
    EXPECT_TRUE(tree.refresh());
    EXPECT_EQ(describeRows(), (std::vector<std::string>{"docs:0+", "guide:1", "notes:1", "media:0-", "readme:0"}));

    EXPECT_FALSE(tree.toggle("docs"));
    EXPECT_TRUE(tree.refresh());
    EXPECT_EQ(describeRows(), (std::vector<std::string>{"docs:0-", "media:0-", "readme:0"}));
}

TEST_F(CollectionTreeTest, OpensTheItemsItNamesOnceTheyArrive) {
    // An open item that the tree does not hold yet opens as soon as the app gives it.
    tree.setExpanded({"docs"});
    tree.refresh();
    EXPECT_TRUE(tree.getRows().empty());

    tree.setItems(makeItems());
    tree.refresh();
    EXPECT_EQ(describeRows(), (std::vector<std::string>{"docs:0+", "guide:1", "notes:1", "media:0-", "readme:0"}));
}

TEST_F(CollectionTreeTest, AsksOnceForTheChildrenOfAnOpenItemThatLoadsThem) {
    tree.setItems(makeItems());
    tree.refresh();
    EXPECT_FALSE(tree.hasLoads());
    EXPECT_TRUE(takeLoads().empty());

    // The open item shows one row for its children while they load, and the tree asks for them once.
    tree.toggle("media");
    tree.refresh();
    EXPECT_EQ(describeRows(), (std::vector<std::string>{"docs:0-", "media:0+", "media:1~", "readme:0"}));
    EXPECT_TRUE(tree.hasLoads());
    EXPECT_EQ(takeLoads(), (std::vector<std::string>{"media"}));
    EXPECT_TRUE(takeLoads().empty());

    // Closing the item drops its load, so opening it again asks again.
    tree.toggle("media");
    tree.refresh();
    EXPECT_FALSE(tree.hasLoads());
    EXPECT_TRUE(takeLoads().empty());
    tree.toggle("media");
    tree.refresh();
    EXPECT_EQ(takeLoads(), (std::vector<std::string>{"media"}));

    // Once the app gives the children, they show in place of the row that loads.
    std::vector<CollectionTree::Item> items = makeItems();
    items[1] = {.id = "media", .children = {{.id = "song"}}};
    tree.setItems(std::move(items));
    tree.refresh();
    EXPECT_EQ(describeRows(), (std::vector<std::string>{"docs:0-", "media:0+", "song:1", "readme:0"}));
    EXPECT_FALSE(tree.hasLoads());
    EXPECT_TRUE(takeLoads().empty());
}

} // namespace haylen::ui
