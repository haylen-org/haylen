#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::procedural3d::WaveFunctionCollapse3D::Rules> {
    static constexpr const char* kName = "haylen.WaveFunctionCollapseRules3D";
    using Storage = haylen::procedural3d::WaveFunctionCollapse3D::Rules;
};

} // namespace haylen::lua

namespace haylen::lua::procedural3d {

// Installs the functions of `haylen.procedural3d` that fill grids with tiles by their rules, and the class of the rules.
class WaveFunctionCollapse3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    using WaveFunctionCollapse3D = haylen::procedural3d::WaveFunctionCollapse3D;

    static constexpr std::array<std::string_view, 10> kRulesFields{"tiles", "connections", "oneSided", "aligned", "allow", "sample", "periodicSample", "turned", "turns", "weights"};
    static constexpr std::array<std::string_view, 9> kFillFields{"width", "height", "depth", "periodic", "attempts", "fixed", "border", "seed", "random"};
    static constexpr std::array<std::string_view, 3> kTileFields{"sides", "turns", "weight"};
    static constexpr std::array<std::string_view, 6> kSideFields{"right", "up", "back", "left", "down", "forward"};
    static constexpr std::array<std::string_view, 3> kAxisFields{"x", "y", "z"};

    // What a table says about the rules, which a job turns into them, since a set of many tiles pairs each one with every other.
    struct RulesTable {
        struct Pair {
            haylen::procedural3d::TileGrid3D::Tile first{};
            haylen::procedural3d::TileGrid3D::Tile second{};
            WaveFunctionCollapse3D::Direction direction = WaveFunctionCollapse3D::Direction::Right;
        };

        WaveFunctionCollapse3D::SidedSet set{};
        bool hasNames = false;
        std::optional<haylen::procedural3d::TileGrid3D> sample{};
        std::array<bool, 3> periodicSample{};
        std::vector<int> turns{};
        std::vector<Pair> allowed{};
        bool isTurned = false;
        std::vector<float> weights{};

        [[nodiscard]] WaveFunctionCollapse3D::Rules build() const;

      private:
        // The rules of the sample, of the names on the sides of the tiles, or without any allowed neighbors, in this order.
        [[nodiscard]] WaveFunctionCollapse3D::Rules start() const;
    };

    // Reads `true` for every axis or a table with the axes that repeat, such as `{x = true, z = true}`.
    [[nodiscard]] static std::array<bool, 3> readAxes(lua_State* L, int index);
    static void readAxes(lua_State* L, const lua::Options& fields, const char* field, std::array<bool, 3>& axes);
    static void readSides(lua_State* L, const lua::Options& fields, const char* field, std::array<std::string, WaveFunctionCollapse3D::kSides>& sides);
    static void readTiles(lua_State* L, const lua::Options& fields, RulesTable& table);
    static void readPairs(lua_State* L, const lua::Options& fields, RulesTable& table);
    [[nodiscard]] static RulesTable readRules(lua_State* L, const lua::Options& fields);
    [[nodiscard]] static WaveFunctionCollapse3D::Options readOptions(lua_State* L, const lua::Options& fields);
    static void pushGrid(lua_State* L, const std::shared_ptr<haylen::procedural3d::TileGrid3D>& grid);

    static int waveFunctionCollapse(lua_State* L);
    static int waveFunctionCollapseAsync(lua_State* L);
    static int waveFunctionCollapseRules(lua_State* L);

    static int allowed(lua_State* L);
    static int weight(lua_State* L);
    static int turns(lua_State* L);
    static int tileCount(lua_State* L);
    static int valid(lua_State* L);
};

} // namespace haylen::lua::procedural3d
