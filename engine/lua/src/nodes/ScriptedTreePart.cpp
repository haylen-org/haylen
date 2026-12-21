#include "nodes/ScriptedTreePart.hpp"

#include "haylen/core/Fnv1a.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::nodes {

ScriptedTreePart::ScriptedTreePart(lua_State* L, int tree, int dataTables, std::string_view name) : object(L, tree), nodes(NodeBinding::checkTree(L, tree)), data(L, dataTables, name) {}

std::uint64_t ScriptedTreePart::save(std::uint64_t step) {
    const std::uint64_t nodesHash = nodes.save(step);
    const std::uint64_t dataHash = data.save(step);
    haylen::core::Fnv1a<std::uint64_t> hash;
    hash.mix(nodesHash);
    hash.mix(dataHash);
    return hash.getValue();
}

// The tree comes back first, so the nodes that the step did not hold are gone with their tables and the data of each node that came back lands under its key.
void ScriptedTreePart::restore(std::uint64_t step) {
    nodes.restore(step);
    data.restore(step);
}

void ScriptedTreePart::discard(std::uint64_t before) noexcept {
    nodes.discard(before);
    data.discard(before);
}

} // namespace haylen::lua::nodes
