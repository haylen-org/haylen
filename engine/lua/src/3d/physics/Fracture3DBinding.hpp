#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/Fracture3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::Fracture3D>> {
    static constexpr const char* kName = "haylen.Fracture3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::Fracture3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `Fracture3D` class of `haylen.physics3d`, which breaks bodies into pieces when a hit carries enough energy, and the functions of the module that cut and split shapes into pieces. A piece is a table `{shape, position, rotation}` in the space of its body.
class Fracture3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions that cut and split shapes on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // The method `world:addFracture` of `PhysicsWorld3D`, whose fractures keep their world alive.
    static int addFracture(lua_State* L);

  private:
    using ScriptedFracture = ScriptedHelper3D<haylen::physics3d::Fracture3D>;
    using Options = haylen::physics3d::Fracture3D::Options;
    using Piece = haylen::physics3d::Fracture3D::Piece;

    static constexpr std::array<std::string_view, 4> kFractureFields{"maxPieces", "pieceLifetime", "seed", "minPieceSize"};
    static constexpr std::array<std::string_view, 3> kBreakableFields{"energy", "cuts", "pieces"};
    static constexpr std::array<std::string_view, 3> kPieceFields{"shape", "position", "rotation"};
    static constexpr std::array<std::string_view, 3> kCutFields{"cuts", "seed", "minPieceSize"};
    static constexpr std::array<std::string_view, 2> kSplitFields{"seed", "minPieceSize"};

    // Returns the fracture at index 1, and raises an error once its world was destroyed.
    [[nodiscard]] static haylen::physics3d::Fracture3D& check(lua_State* L);

    [[nodiscard]] static std::uint64_t readSeed(lua_State* L, int index, std::uint64_t seed);
    [[nodiscard]] static std::vector<Piece> readPieces(lua_State* L, int index);
    static void pushPieces(lua_State* L, const std::vector<Piece>& pieces);
    static void pushBodies(lua_State* L, int worldIndex, const std::vector<haylen::physics3d::Body3D>& bodies);

    static int cutShape(lua_State* L);
    static int splitVoronoi(lua_State* L);
    static int piecesFromGltf(lua_State* L);

    static int addBody(lua_State* L);
    static int removeBody(lua_State* L);
    static int hasBody(lua_State* L);
    static int shatter(lua_State* L);
    static int remove(lua_State* L);
    static int isValid(lua_State* L);
    static int getBreaks(lua_State* L);
    static int getPieceCount(lua_State* L);
    static int getMaxPieces(lua_State* L);
    static int setMaxPieces(lua_State* L);
    template <auto Field> static int getOption(lua_State* L);
    template <auto Field> static int setOption(lua_State* L);
};

} // namespace haylen::lua::physics3d
