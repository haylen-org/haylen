#pragma once

#include <array>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/ModelExport3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Writes nodes of 3D into GLB files for `haylen.graphics3d`, one node or a list of nodes with everything below them.
class ModelExport3DBinding final {
  public:
    // Resolves with the bytes of the file, a string, with `encodeModelAsync(nodes[, {images, quality, animations, quantize, compress, owner, cancel}])`.
    static int encodeAsync(lua_State* L);

    // Writes the file into the user storage under the path with `writeModelAsync(nodes, path[, {images, quality, animations, quantize, compress, owner, cancel}])` and resolves with `true`.
    static int writeAsync(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kFields{"images", "quality", "animations", "quantize", "compress"};

    // Reads the node or the list of nodes at the index, and gives the nodes the data that Lua changed in their tables, which the file holds.
    [[nodiscard]] static std::vector<haylen::nodes3d::Node3D> readNodes(lua_State* L, int index);
    [[nodiscard]] static haylen::graphics3d::ModelExport3D readOptions(lua_State* L, int index);
};

} // namespace haylen::lua::graphics3d
