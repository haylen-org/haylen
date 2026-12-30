#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Mesh2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics2d::Mesh2D> {
    static constexpr const char* kName = "haylen.Mesh2D";
    using Storage = std::shared_ptr<haylen::graphics2d::Mesh2D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics2d {

// Installs the `Mesh2D` class of `haylen.graphics2d`, whose vertices and indices count from one, and reads the vertex and index lists that `graphics2d.drawMesh` takes too.
class Mesh2DBinding final {
  public:
    static constexpr std::array<std::string_view, 5> kVertexFields{"x", "y", "u", "v", "color"};

    static void install(lua_State* L);

    // Creates a mesh with `graphics2d.newMesh(texture or nil, vertices, indices)`.
    static int create(lua_State* L);

    // Creates a grid with `graphics2d.newGridMesh(texture or nil, columns, rows, {x, y, width, height, source})`.
    static int createGrid(lua_State* L);

    static void readVertex(lua_State* L, int index, haylen::graphics2d::MeshVertex2D& vertex);
    static void readVertices(lua_State* L, int index, std::vector<haylen::graphics2d::MeshVertex2D>& vertices);
    static void readIndices(lua_State* L, int index, std::vector<std::uint32_t>& indices);

  private:
    static constexpr std::array<std::string_view, 4> kDrawFields{"rotation", "scaleX", "scaleY", "fadeEdges"};
    static constexpr std::array<std::string_view, 5> kGridFields{"x", "y", "width", "height", "source"};

    // Kept from call to call on the frame thread, so positions set from a list every frame allocate nothing once they have grown.
    inline static std::vector<float> positionScratch;

    static int setPositions(lua_State* L);
    static int readPositions(lua_State* L);
    static int setVertex(lua_State* L);
    static int vertexAt(lua_State* L);
    static int setIndices(lua_State* L);
    static int draw(lua_State* L);
    static int vertexCount(lua_State* L);
    static int indexCount(lua_State* L);
    static int bounds(lua_State* L);
    static int getTexture(lua_State* L);
    static int setTexture(lua_State* L);

    // Returns the vertex the argument at the index names, counted from one.
    [[nodiscard]] static std::size_t checkVertex(lua_State* L, int index, const haylen::graphics2d::Mesh2D& mesh);
    [[nodiscard]] static std::size_t checkFirst(lua_State* L, int index);
};

} // namespace haylen::lua::graphics2d
