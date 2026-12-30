#include "3d/physics/Fracture3DBinding.hpp"

#include <array>
#include <memory>
#include <stdexcept>

#include "3d/gltf/Gltf3DBinding.hpp"
#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::Fracture3D;

Fracture3D& Fracture3DBinding::check(lua_State* L) {
    ScriptedFracture& scripted = lua::Userdata::check<ScriptedFracture>(L, 1);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the fracture was destroyed.");
    }

    return scripted.helper;
}

std::uint64_t Fracture3DBinding::readSeed(lua_State* L, int index, std::uint64_t seed) {
    if (lua_getfield(L, index, "seed") != LUA_TNIL) {
        int whole = 0;
        const lua_Integer value = lua_tointegerx(L, -1, &whole);
        if (whole == 0) {
            throw std::runtime_error("The \"seed\" of a fracture must be a whole number.");
        }

        seed = static_cast<std::uint64_t>(value);
    }

    lua_pop(L, 1);
    return seed;
}

// Reads a list of pieces `{shape, position, rotation}`, whose place and rotation default to the middle of the body and no turn.
std::vector<Fracture3DBinding::Piece> Fracture3DBinding::readPieces(lua_State* L, int index) {
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const int list = lua_absindex(L, index);
    std::vector<Piece> pieces;
    const lua_Integer count = luaL_len(L, list);
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, list, item);
        lua::Table::requireItemType(L, "pieces", item, LUA_TTABLE);
        const lua::Options fields(L, -1, {kPieceFields});
        Piece piece;
        lua_getfield(L, -1, "shape");
        piece.shape = CollisionShape3DBinding::check(L, -1);
        lua_pop(L, 1);
        fields.read("position", piece.position);
        fields.read("rotation", piece.rotation);
        pieces.push_back(std::move(piece));
        lua_pop(L, 1);
    }

    return pieces;
}

void Fracture3DBinding::pushPieces(lua_State* L, const std::vector<Piece>& pieces) {
    lua_createtable(L, static_cast<int>(pieces.size()), 0);
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        lua_createtable(L, 0, 3);
        CollisionShape3DBinding::push(L, pieces[index].shape);
        lua_setfield(L, -2, "shape");
        lua::Stack::push(L, pieces[index].position);
        lua_setfield(L, -2, "position");
        lua::Stack::push(L, pieces[index].rotation);
        lua_setfield(L, -2, "rotation");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void Fracture3DBinding::pushBodies(lua_State* L, int worldIndex, const std::vector<haylen::physics3d::Body3D>& bodies) {
    const int world = lua_absindex(L, worldIndex);
    lua_createtable(L, static_cast<int>(bodies.size()), 0);
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        Physics3DBinding::pushBody(L, world, bodies[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

// Cuts a solid convex shape with `cutShape(shape, point[, {cuts, seed, minPieceSize}])` by planes through a point of its space, into pieces of the backend of the shape.
int Fracture3DBinding::cutShape(lua_State* L) {
    const auto& shape = CollisionShape3DBinding::check(L, 1);
    const haylen::math::Vec3 point = lua::Stack::read<haylen::math::Vec3>(L, 2);
    int cuts = 3;
    std::uint64_t seed = 1;
    float minPieceSize = Options{}.minPieceSize;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kCutFields});
        fields.read("cuts", cuts);
        fields.read("minPieceSize", minPieceSize);
        seed = readSeed(L, 3, seed);
    }

    const std::shared_ptr<haylen::physics3d::Backend3D> backend = Physics3DBinding::findBackend(L, shape->getBackendName());
    pushPieces(L, Fracture3D::cut(*backend, *shape, point, cuts, seed, minPieceSize));
    return 1;
}

// Splits a solid convex shape into Voronoi cells of the backend of the shape with `splitVoronoi(shape, count[, {seed, minPieceSize}])`.
int Fracture3DBinding::splitVoronoi(lua_State* L) {
    const auto& shape = CollisionShape3DBinding::check(L, 1);
    const lua_Integer count = luaL_checkinteger(L, 2);
    luaL_argcheck(L, count > 0, 2, "a count of pieces above zero expected");
    std::uint64_t seed = 1;
    float minPieceSize = Options{}.minPieceSize;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kSplitFields});
        fields.read("minPieceSize", minPieceSize);
        seed = readSeed(L, 3, seed);
    }

    const std::shared_ptr<haylen::physics3d::Backend3D> backend = Physics3DBinding::findBackend(L, shape->getBackendName());
    pushPieces(L, Fracture3D::splitVoronoi(*backend, *shape, static_cast<std::size_t>(count), seed, minPieceSize));
    return 1;
}

// Reads the pieces that `haylen app bake fracture` wrote for a node with `piecesFromGltf(document, node[, {backend}])`, where the node is a node table of the document, as shapes of the selected backend unless `backend` names another.
int Fracture3DBinding::piecesFromGltf(lua_State* L) {
    const haylen::gltf::GltfDocument3D& document = lua::Userdata::check<haylen::gltf::GltfDocument3D>(L, 1);
    const std::size_t node = lua::gltf::Gltf3DBinding::checkObject(L, 2, "nodes", document.nodes.size());
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {Physics3DBinding::kBackendFields});
    }

    const std::shared_ptr<haylen::physics3d::Backend3D> backend = Physics3DBinding::readBackend(L, 3);
    pushPieces(L, Fracture3D::piecesFromGltf(*backend, document, node));
    return 1;
}

// Makes a fracture with `world:addFracture([{maxPieces, pieceLifetime, seed, minPieceSize}])`. Its user value is the world object.
int Fracture3DBinding::addFracture(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 1);
    Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFractureFields});
        lua_Integer most = static_cast<lua_Integer>(options.maxPieces);
        fields.read("maxPieces", most);
        luaL_argcheck(L, most > 0, 2, "a \"maxPieces\" above zero expected");
        options.maxPieces = static_cast<std::size_t>(most);
        fields.read("pieceLifetime", options.pieceLifetime);
        fields.read("minPieceSize", options.minPieceSize);
        options.seed = readSeed(L, 2, options.seed);
    }

    lua::Userdata::emplace<ScriptedFracture>(L, world, options);
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1);
    return 1;
}

// Makes a body breakable with `addBody(body[, {energy, cuts, pieces}])`.
int Fracture3DBinding::addBody(lua_State* L) {
    Fracture3D& fracture = check(L);
    const haylen::physics3d::Body3D& body = Body3DBinding::check(L, 2);
    Fracture3D::Breakable breakable;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kBreakableFields});
        fields.read("energy", breakable.energy);
        fields.read("cuts", breakable.cuts);
        if (lua_getfield(L, 3, "pieces") != LUA_TNIL) {
            breakable.pieces = readPieces(L, -1);
        }

        lua_pop(L, 1);
    }

    fracture.addBody(body, std::move(breakable));
    return 0;
}

int Fracture3DBinding::removeBody(lua_State* L) {
    check(L).removeBody(Body3DBinding::check(L, 2));
    return 0;
}

int Fracture3DBinding::hasBody(lua_State* L) {
    lua::Stack::push(L, check(L).hasBody(Body3DBinding::check(L, 2)));
    return 1;
}

// Breaks a body at once with `shatter(body, point)` and returns the list of its pieces.
int Fracture3DBinding::shatter(lua_State* L) {
    const std::vector<haylen::physics3d::Body3D> pieces = check(L).shatter(Body3DBinding::check(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3));
    lua_getiuservalue(L, 1, 1);
    pushBodies(L, -1, pieces);
    return 1;
}

int Fracture3DBinding::remove(lua_State* L) {
    lua::Userdata::check<ScriptedFracture>(L, 1).helper.remove();
    lua_getiuservalue(L, 1, 1);
    lua::KeptObjects::release(L, -1, 1);
    return 0;
}

int Fracture3DBinding::isValid(lua_State* L) {
    const ScriptedFracture& scripted = lua::Userdata::check<ScriptedFracture>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

// Returns the list of the breaks of the last step, each `{body, pieces, point, energy}`.
int Fracture3DBinding::getBreaks(lua_State* L) {
    const std::vector<Fracture3D::Break>& breaks = check(L).getBreaks();
    lua_getiuservalue(L, 1, 1);
    const int world = lua_gettop(L);
    lua_createtable(L, static_cast<int>(breaks.size()), 0);
    for (std::size_t index = 0; index < breaks.size(); ++index) {
        lua_createtable(L, 0, 4);
        Physics3DBinding::pushBody(L, world, breaks[index].body);
        lua_setfield(L, -2, "body");
        pushBodies(L, world, breaks[index].pieces);
        lua_setfield(L, -2, "pieces");
        lua::Stack::push(L, breaks[index].point);
        lua_setfield(L, -2, "point");
        lua::Stack::push(L, breaks[index].energy);
        lua_setfield(L, -2, "energy");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Fracture3DBinding::getPieceCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getPieceCount()));
    return 1;
}

int Fracture3DBinding::getMaxPieces(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getOptions().maxPieces));
    return 1;
}

int Fracture3DBinding::setMaxPieces(lua_State* L) {
    Fracture3D& fracture = check(L);
    const lua_Integer most = luaL_checkinteger(L, 3);
    luaL_argcheck(L, most > 0, 3, "a count above zero expected");
    Options options = fracture.getOptions();
    options.maxPieces = static_cast<std::size_t>(most);
    fracture.setOptions(options);
    return 0;
}

template <auto Field> int Fracture3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().*Field);
    return 1;
}

template <auto Field> int Fracture3DBinding::setOption(lua_State* L) {
    Fracture3D& fracture = check(L);
    Options options = fracture.getOptions();
    options.*Field = lua::Stack::read<float>(L, 3);
    fracture.setOptions(options);
    return 0;
}

void Fracture3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"cutShape", &lua::Binding::native<&cutShape>},
        {"splitVoronoi", &lua::Binding::native<&splitVoronoi>},
        {"piecesFromGltf", &lua::Binding::native<&piecesFromGltf>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void Fracture3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedFracture>(L).function("addBody", &lua::Binding::native<&addBody>).function("removeBody", &lua::Binding::native<&removeBody>).function("hasBody", &lua::Binding::native<&hasBody>).function("shatter", &lua::Binding::native<&shatter>).function("remove", &lua::Binding::native<&remove>).property("valid", &lua::Binding::native<&isValid>).property("breaks", &lua::Binding::native<&getBreaks>).property("pieceCount", &lua::Binding::native<&getPieceCount>).property("maxPieces", &lua::Binding::native<&getMaxPieces>, &lua::Binding::native<&setMaxPieces>).property("pieceLifetime", &lua::Binding::native<&getOption<&Options::pieceLifetime>>, &lua::Binding::native<&setOption<&Options::pieceLifetime>>).property("minPieceSize", &lua::Binding::native<&getOption<&Options::minPieceSize>>, &lua::Binding::native<&setOption<&Options::minPieceSize>>).install();
}

} // namespace haylen::lua::physics3d
