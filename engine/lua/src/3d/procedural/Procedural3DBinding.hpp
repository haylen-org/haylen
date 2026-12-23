#pragma once

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <span>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/spatial/Cell.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::procedural3d {

// Installs `haylen.procedural3d` with the functions and classes of the binding of each generator, which share what this class reads and pushes.
class Procedural3DBinding final {
  public:
    static void install(lua_State* L);

    // Turns the geometry of a generator into the data of a mesh without a copy, or into nothing without triangles, on any thread.
    [[nodiscard]] static std::shared_ptr<haylen::graphics3d::MeshData3D> makeMesh(haylen::procedural3d::Geometry3D geometry);

    // Pushes the data as a `MeshData3D`, or `nil` for nothing.
    static void pushMesh(lua_State* L, const std::shared_ptr<haylen::graphics3d::MeshData3D>& mesh);

    // Cells of grids, voxels and chunks are vectors of whole numbers in Lua, so an app adds the normal of a hit to its voxel to reach the one in front of it.
    [[nodiscard]] static haylen::spatial3d::Cell toCell(haylen::math::Vec3 value);
    [[nodiscard]] static haylen::spatial3d::Cell readCell(lua_State* L, int index);
    static void pushCell(lua_State* L, const haylen::spatial3d::Cell& cell);
    static void pushCells(lua_State* L, std::span<const haylen::spatial3d::Cell> cells);

    // Writes matrices as the copies of a mesh instance take them, 16 floats by columns for each. Throws `std::invalid_argument` for more than a float buffer holds.
    [[nodiscard]] static std::shared_ptr<haylen::core::FloatBuffer> toBuffer(std::span<const haylen::math::Mat4> transforms);
    [[nodiscard]] static std::shared_ptr<haylen::core::FloatBuffer> toBuffer(std::span<const float> values);

    // Calls `read(index)` with the stack index of each table of the list that the option named `field` holds, and does nothing without the option.
    template <typename Read> static void readTables(lua_State* L, const lua::Options& options, const char* field, const Read& read) {
        if (!options.push(field)) {
            return;
        }

        lua::Table::requireType(L, field, LUA_TTABLE);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, -1, item);
            lua::Table::requireItemType(L, field, item, LUA_TTABLE);
            read(lua_gettop(L));
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }

  private:
    static constexpr std::size_t kMatrixFloats = 16;

    static int open(lua_State* L);
};

} // namespace haylen::lua::procedural3d
