#pragma once

#include <lua.hpp>

#include <cstdint>
#include <string_view>

#include "core/ScriptedTablePart.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::lua::nodes {

// The part of the snapshots of a tree of nodes that joins them from Lua, which keeps the states of the tree and the data tables of its nodes by the key of each node, so a node that a restore brings back finds its table again and a table that changed after the step takes its values back. The data tables hold what `snapshots.addTable` holds.
class ScriptedTreePart final : public haylen::core::SnapshotPartProvider {
  public:
    // Takes the tree at the index and the table of the data tables of its nodes at the other index.
    ScriptedTreePart(lua_State* L, int tree, int dataTables, std::string_view name);

    [[nodiscard]] std::uint64_t save(std::uint64_t step) override;
    void restore(std::uint64_t step) override;
    void discard(std::uint64_t before) noexcept override;

  private:
    lua::Reference object;
    haylen::core::StatePart<haylen::nodes::NodeTree> nodes;
    lua::core::ScriptedTablePart data;
};

} // namespace haylen::lua::nodes
