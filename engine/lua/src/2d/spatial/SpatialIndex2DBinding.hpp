#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "2d/spatial/ScriptedIndex2D.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/math/Ray2D.hpp"

namespace haylen::lua::spatial2d {

// Installs the `HashGrid2D`, `QuadTree2D`, `AabbTree2D` and `KdTree2D` classes of `haylen.spatial2d`. Each stores any Lua value, keyed by identity like table keys, and all share their query methods. The user value of a structure holds `ids`, which maps each stored value to its id, and `values`, which maps ids back.
class SpatialIndex2DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the constructors of the structures on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kQuadTreeFields{"maxEntries", "maxDepth"};
    static constexpr std::array<std::string_view, 1> kRaycastFields{"limit"};
    static constexpr std::array<std::string_view, 2> kNearestFields{"maxDistance", "accept"};
    static constexpr std::array<std::string_view, 2> kKNearestFields{"maxDistance", "results"};

    // Each entry of a batch of rectangles takes four numbers, its smallest corner and then its largest, and each entry of a batch of circles three, its center and its radius.
    static constexpr std::size_t kRectFloats = 4;
    static constexpr std::size_t kCircleFloats = 3;

    static void resetTables(lua_State* L, int owner);
    [[nodiscard]] static std::optional<std::uint64_t> idOf(lua_State* L, int valueIndex);

    // Remembers the value at the stack index under the id, after the structure accepted it.
    static void remember(lua_State* L, int valueIndex, std::uint64_t id);

    // Forgets the values of the ids from `first` up to `end`, which a refused batch gave out.
    static void forgetFrom(lua_State* L, std::uint64_t first, std::uint64_t end);

    // Stores the value at index 2 in the structure with `storeEntry(id)`, reusing its id or giving it the next one.
    template <typename Structure, typename Store> static void store(lua_State* L, ScriptedIndex2D<Structure>& self, Store&& storeEntry);

    // Pushes the values of the ids as a list, into the table at `results` when it is given, whose later items it clears, or into a new table.
    static void pushValues(lua_State* L, const std::vector<std::uint64_t>& ids, int results);
    static void pushHits(lua_State* L, const haylen::math::Ray2D& ray, const std::vector<haylen::spatial2d::SpatialRayHit2D>& hits);

    // Reads the list of values at index 2 and the float buffer at index 3 into the ids and the bounds of the structure, `floats` numbers for each value, and stores them with `apply()`.
    template <typename Structure, typename Apply> static void storeBatch(lua_State* L, ScriptedIndex2D<Structure>& self, std::size_t floats, Apply&& apply);

    static int newHashGrid(lua_State* L);
    static int newQuadTree(lua_State* L);
    static int newAabbTree(lua_State* L);
    static int newKdTree(lua_State* L);

    template <typename Structure> static int set(lua_State* L);
    template <typename Structure> static int setAll(lua_State* L);
    static int setPoint(lua_State* L);
    static int setAllPoints(lua_State* L);
    template <typename Structure> static int remove(lua_State* L);
    template <typename Structure> static int has(lua_State* L);
    template <typename Structure> static int boundsOf(lua_State* L);
    static int circleOf(lua_State* L);
    template <typename Structure> static int build(lua_State* L);
    template <typename Structure> static int isBuilt(lua_State* L);
    template <typename Structure> static int query(lua_State* L);
    template <typename Structure> static int queryCircle(lua_State* L);
    template <typename Structure> static int queryPoint(lua_State* L);
    template <typename Structure> static int raycast(lua_State* L);
    template <typename Structure> static int nearest(lua_State* L);
    template <typename Structure> static int nearestList(lua_State* L);
    template <typename Structure> static int clear(lua_State* L);
    template <typename Structure> static int size(lua_State* L);
    static int cellSize(lua_State* L);
    static int quadTreeBounds(lua_State* L);
    static int nodeCount(lua_State* L);
    static int height(lua_State* L);
    static int margin(lua_State* L);

    // Adds the methods every structure shares to its class.
    template <typename Structure> static lua::ClassBuilder<ScriptedIndex2D<Structure>>& addQueries(lua::ClassBuilder<ScriptedIndex2D<Structure>>& builder);
};

} // namespace haylen::lua::spatial2d
