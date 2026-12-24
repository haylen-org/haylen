#pragma once

#include <cstdint>
#include <memory>

namespace haylen::core {
class Engine;
}

namespace haylen::nodes2d {

class NodeTree2D;

// Finds the 2D trees that plugins name by their keys.
class NodeKeys2D final {
  public:
    // Returns the 2D tree of the key. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a key that no world that lives holds a 2D tree of, and for every key in an app without the nodes.
    [[nodiscard]] static std::shared_ptr<NodeTree2D> requireTree(const core::Engine& engine, std::uint64_t key);
};

} // namespace haylen::nodes2d
