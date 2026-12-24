#include "3d/graphics/ScriptedPickSource3D.hpp"

#include <format>
#include <optional>
#include <stdexcept>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "debug/PickRegistry.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics3d {

using haylen::debug::Picking;
using haylen::graphics3d::MeshInstance3D;
using haylen::graphics3d::RenderWorld3D;

ScriptedPickSource3D::ScriptedPickSource3D(lua_State* L, int index, int owner, std::string_view name) : source(name), main(lua::Runtime::getMainThread(L)) {
    luaL_checktype(L, index, LUA_TTABLE);
    static_cast<void>(lua::Options(L, index, {kSourceFields}));
    placeFunction = lua::Owners::readFunction(L, index, "place", owner);
    moveFunction = lua::Owners::readFunction(L, index, "move", owner);
    if (!placeFunction) {
        throw std::invalid_argument(std::format("The source of picks \"{}\" needs a function in \"place\", which tells where an instance stands.", name));
    }
}

bool ScriptedPickSource3D::place(const RenderWorld3D& world, MeshInstance3D instance, Picking::Placement3D& placement) const {
    bool placed = false;
    // clang-format off
    lua::Runtime::protectedRun(main, [&](lua_State* L) {
        if (!pushCall(L, *placeFunction, world, instance)) {
            return;
        }

        lua_call(L, 1, 1);
        if (!lua_isnil(L, -1)) {
            readPlacement(L, placement);
            placed = true;
        }
    });
    // clang-format on
    return placed;
}

void ScriptedPickSource3D::move(RenderWorld3D& world, MeshInstance3D instance, const haylen::math::Mat4& transform) const {
    // clang-format off
    lua::Runtime::protectedRun(main, [&](lua_State* L) {
        if (pushCall(L, *moveFunction, world, instance)) {
            lua::Stack::push(L, transform);
            lua_call(L, 2, 0);
        }
    });
    // clang-format on
}

bool ScriptedPickSource3D::pushCall(lua_State* L, const lua::Owners::Function& function, const RenderWorld3D& world, MeshInstance3D instance) {
    if (!lua::debug::PickRegistry::push(L, Picking::ownerOf(&world))) {
        return false;
    }

    const int drawn = lua_gettop(L);
    if (!function.push(L)) {
        lua_pop(L, 1);
        return false;
    }

    lua::Userdata::emplace<MeshInstance3D>(L, instance);
    lua::Userdata::setField(L, -1, "world", drawn);
    lua_remove(L, drawn);
    return true;
}

void ScriptedPickSource3D::readPlacement(lua_State* L, Picking::Placement3D& placement) const {
    const int index = lua_gettop(L);
    if (lua_type(L, index) != LUA_TTABLE) {
        throw std::invalid_argument(std::format("The function \"place\" of the source of picks \"{}\" must return a table with the \"transform\" of the instance, or nil for an instance that it does not place.", source));
    }

    const lua::Options fields(L, index, {kPlacementFields});
    std::optional<haylen::math::Mat4> transform;
    fields.read("transform", transform);
    if (!transform) {
        throw std::invalid_argument(std::format("The table that \"place\" of the source of picks \"{}\" returns needs a \"transform\", the matrix of the instance in the space of its parent.", source));
    }

    placement.transform = *transform;
    fields.read("parent", placement.parent);
    placement.movable = moveFunction != nullptr;
}

} // namespace haylen::lua::graphics3d
