#pragma once

#include <array>
#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/MaterialGraph3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::MaterialGraph3D> {
    static constexpr const char* kName = "haylen.MaterialGraph3D";
    using Storage = std::shared_ptr<haylen::graphics3d::MaterialGraph3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `MaterialGraph3D` class of `haylen.graphics3d`, the graph of a material that `graphics3d.newMaterialGraph` makes and that tools build, check and save through the development server.
class MaterialGraph3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes an empty graph, or the graph of the text of a `.materialgraph` file with `newMaterialGraph(text)`.
    static int create(lua_State* L);

  private:
    using MaterialGraph3D = haylen::graphics3d::MaterialGraph3D;

    static constexpr std::array<std::string_view, 5> kParameterFields{"type", "color", "range", "unit", "group"};
    static constexpr std::array<std::string_view, 6> kNodeFields{"id", "inputs", "texture", "steps", "name", "subgraph"};
    static constexpr std::array<std::string_view, 3> kFunctionFields{"inputs", "returns", "code"};
    static constexpr std::array<std::string_view, 2> kSubgraphFields{"inputs", "outputs"};
    static constexpr std::array<std::string_view, 4> kLinkFields{"node", "parameter", "output", "channels"};
    static constexpr std::array<std::string_view, 1> kPlaceFields{"subgraph"};

    static int addParameter(lua_State* L);
    static int addFunction(lua_State* L);
    static int addSubgraph(lua_State* L);
    static int removeParameter(lua_State* L);
    static int removeFunction(lua_State* L);
    static int removeSubgraph(lua_State* L);
    static int addNode(lua_State* L);
    static int removeNode(lua_State* L);
    static int setInput(lua_State* L);
    static int getDocument(lua_State* L);
    static int getFeatures(lua_State* L);
    static int setFeatures(lua_State* L);
    static int getText(lua_State* L);
    static int getProblems(lua_State* L);
    static int saveAsync(lua_State* L);

    // Reads the subgraph that the options table at index names, or an empty name for the graph itself.
    [[nodiscard]] static std::string readPlace(lua_State* L, int index);

    // Reads what an input takes from the value at index: a number, a vector or a table that links a node or a parameter.
    [[nodiscard]] static MaterialGraph3D::Input readInput(lua_State* L, int index);
    [[nodiscard]] static std::map<std::string, MaterialGraph3D::Input> readInputs(lua_State* L, const lua::Options& options);
    [[nodiscard]] static std::map<std::string, MaterialGraph3D::ValueType> readPorts(lua_State* L, const lua::Options& options, const char* field);

    // Calls `read` for every entry of the table that the field of the options holds, with its name and its value on the top of the stack.
    template <typename Read> static void readEntries(lua_State* L, const lua::Options& options, const char* field, Read&& read);
};

} // namespace haylen::lua::graphics3d
