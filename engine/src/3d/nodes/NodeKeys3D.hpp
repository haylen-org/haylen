#pragma once

#include <cstdint>
#include <memory>

namespace haylen::core {
class Engine;
}

namespace haylen::nodes3d {

class NodeTree3D;

// Finds the 3D trees that plugins name by their keys.
class NodeKeys3D final {
  public:
    // Returns the 3D tree of the key. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a key that no world that lives holds a 3D tree of, and for every key in an app without the nodes.
    [[nodiscard]] static std::shared_ptr<NodeTree3D> requireTree(const core::Engine& engine, std::uint64_t key);
};

} // namespace haylen::nodes3d
