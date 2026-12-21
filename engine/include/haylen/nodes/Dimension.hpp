#pragma once

#include <cstdint>

namespace haylen::nodes {

// The dimension of a tree of nodes, which decides the transform of its nodes and the component types that its nodes take. Its value is the number of the dimension, which files and messages write.
enum class Dimension : std::uint8_t {
    TwoD = 2,
    ThreeD = 3,
};

} // namespace haylen::nodes
