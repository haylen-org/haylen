#include <gtest/gtest.h>

#include <memory>
#include <vector>

#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/NodeKey.hpp"
#include "haylen/ui/NodeTable.hpp"
#include "support/EngineFixture.hpp"
#include "ui/components/BuiltInComponents.hpp"

namespace haylen::ui {

class NodeTableTest : public ::testing::Test {
  protected:
    NodeTableTest() {
        BuiltInComponents::addAll(registry);
        for (int index = 0; index < 3; ++index) {
            labels.push_back(registry.create("label"));
        }
    }

    test::EngineFixture fixture;
    core::TypeRegistry types;
    ComponentRegistry registry{types, fixture.engine().getAssets()};
    std::vector<std::unique_ptr<Component>> labels;
};

// A slot that a node frees takes the next node with a new generation, so the handle of the node that left never reaches the node that came.
TEST_F(NodeTableTest, ReusesSlotsAndRefusesStaleHandles) {
    NodeTable table;
    const NodeHandle gone = table.add(*labels[0]);
    table.remove(gone);
    EXPECT_FALSE(table.contains(gone));
    EXPECT_EQ(table.size(), 0U);

    const NodeHandle reused = table.add(*labels[1]);
    EXPECT_EQ(reused.index, gone.index);
    EXPECT_NE(reused.generation, gone.generation);
    EXPECT_EQ(table.find(gone), nullptr);
    EXPECT_EQ(table.find(reused), labels[1].get());
    EXPECT_THROW(table.remove(gone), std::logic_error);
}

// The handle of a node that left finds the node that takes its place once the GUI hands the place over, and nothing until then.
TEST_F(NodeTableTest, HandsThePlaceOfANodeToTheNodeAfterIt) {
    NodeTable table;
    const NodeHandle kept = table.add(*labels[0]);
    table.reserve(kept);
    EXPECT_EQ(table.find(kept), nullptr);
    EXPECT_NE(table.add(*labels[1]).index, kept.index);

    table.give(kept, *labels[2]);
    EXPECT_EQ(table.find(kept), labels[2].get());
    EXPECT_EQ(table.size(), 2U);
    EXPECT_THROW(table.give(kept, *labels[0]), std::logic_error);
}

TEST_F(NodeTableTest, NamesNodesByIdOrByTheirPlace) {
    const NodeKey root = NodeKey::forPlace(NodeKey(), "column", 0);
    EXPECT_EQ(NodeKey::forPlace(root, "label", 1), NodeKey::forPlace(root, "label", 1));
    EXPECT_NE(NodeKey::forPlace(root, "label", 1), NodeKey::forPlace(root, "label", 2));
    EXPECT_NE(NodeKey::forPlace(root, "label", 1), NodeKey::forPlace(root, "button", 1));
    EXPECT_NE(NodeKey::forPlace(root, "label", 1), NodeKey::forPlace(NodeKey::forPlace(NodeKey(), "row", 0), "label", 1));
    EXPECT_EQ(NodeKey::forId("title"), NodeKey::forId("title"));
    EXPECT_NE(NodeKey::forId("title"), NodeKey::forPlace(NodeKey(), "title", 0));
}

} // namespace haylen::ui
