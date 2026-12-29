#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/TreesClient.hpp"
#include "haylen/nodes/World.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::nodes {

// Plugins of every language reach the nodes of the worlds by their keys through `haylen.nodes.Trees`.
class TreesServiceTest : public ::testing::Test {
  protected:
    test::EngineFixture fixture;
};

TEST_F(TreesServiceTest, MovesAndReadsManyNodesInOneCallWithoutAllocating) {
    constexpr std::size_t kNodes = 512;
    constexpr std::size_t kFloats = nodes3d::NodeTree3D::kTransformFloats;
    const std::shared_ptr<World> world = fixture.engine().getService<NodesPlugin>().createWorld();
    const std::uint64_t tree = world->getTree<nodes3d::NodeTree3D>()->getKey();
    const auto trees = fixture.engine().getClient<TreesClient>();
    std::vector<std::uint64_t> keys;
    for (std::size_t index = 0; index < kNodes; ++index) {
        keys.push_back(trees.add(tree, 0, "Bird"));
    }

    const varn::dataview::DataView written = varn::dataview::DataView::allocate(kNodes * kFloats * sizeof(float));
    const varn::dataview::DataView read = varn::dataview::DataView::allocate(kNodes * kFloats * sizeof(float));
    core::FloatBuffer places(written);
    const core::FloatBuffer found(read);
    places.fill(0.0F);
    for (std::size_t index = 0; index < kNodes; ++index) {
        places.set(index * kFloats, static_cast<float>(index));
        places.set(index * kFloats + kFloats - 1, 1.0F);
    }

    // The first frame of a flock makes the room that the next ones reuse.
    trees.writeTransforms(tree, keys, written.handle());
    trees.update(tree);
    trees.readWorldTransforms(tree, keys, read.handle());

    places.set((kNodes - 1) * kFloats + 1, 9.0F);
    std::size_t allocated = 0;
    {
        const test::AllocationTracker tracker;
        trees.writeTransforms(tree, keys, written.handle());
        trees.update(tree);
        trees.readWorldTransforms(tree, keys, read.handle());
        allocated = tracker.getAllocations();
    }

    EXPECT_EQ(allocated, 0U);
    EXPECT_FLOAT_EQ(found.get((kNodes - 1) * kFloats), static_cast<float>(kNodes - 1));
    EXPECT_FLOAT_EQ(found.get((kNodes - 1) * kFloats + 1), 9.0F);
}

} // namespace haylen::nodes
