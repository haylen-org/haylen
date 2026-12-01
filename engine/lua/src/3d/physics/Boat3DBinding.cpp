#include "3d/physics/Boat3DBinding.hpp"

#include <memory>

#include "3d/physics/BodyBinding.hpp"
#include "3d/physics/ForceField3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/WorldBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

Boat3DBinding::Boat& Boat3DBinding::check(lua_State* L) {
    ScriptedBoat& scripted = lua::Userdata::check<ScriptedBoat>(L, 1);
    if (scripted.world->isDestroyed()) {
        luaL_error(L, "The 3D physics world of the boat was destroyed.");
    }

    if (!scripted.helper.isValid()) {
        luaL_error(L, "The 3D boat was destroyed.");
    }

    return scripted.helper;
}

// Makes a boat with `world:addBoat(options)`. Its user value is the table of the world object, the body object and the water object.
int Boat3DBinding::addBoat(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::World>& world = lua::Userdata::checkShared<haylen::physics3d::World>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kBoatFields});
    if (lua_getfield(L, 2, "body") == LUA_TNIL || lua_getfield(L, 2, "water") == LUA_TNIL) {
        luaL_error(L, "A 3D boat needs the options \"body\", the dynamic body of its hull, and \"water\", a force field of the kind \"buoyancy\" that it floats on.");
    }

    const int body = lua_absindex(L, -2);
    const int water = lua_absindex(L, -1);
    Boat::Options options;
    options.body = BodyBinding::check(L, body);
    const haylen::physics3d::ForceField3D& field = lua::Userdata::check<ScriptedHelper3D<haylen::physics3d::ForceField3D>>(L, water).helper;
    lua::Table::readField(L, 2, "thrustPoint", options.thrustPoint);
    lua::Table::readField(L, 2, "forward", options.forward);
    lua::Table::readField(L, 2, "up", options.up);
    lua::Table::readField(L, 2, "maxThrust", options.maxThrust);
    lua::Table::readField(L, 2, "maxRudderAngle", options.maxRudderAngle);
    lua::Table::readField(L, 2, "forwardDrag", options.forwardDrag);
    lua::Table::readField(L, 2, "sideDrag", options.sideDrag);
    lua::Table::readField(L, 2, "turnDrag", options.turnDrag);

    lua::Userdata::emplace<ScriptedBoat>(L, world, field, options);
    lua_createtable(L, 3, 0);
    lua_pushvalue(L, 1);
    lua_rawseti(L, -2, kWorldSlot);
    lua_pushvalue(L, body);
    lua_rawseti(L, -2, kBodySlot);
    lua_pushvalue(L, water);
    lua_rawseti(L, -2, kWaterSlot);
    lua_setiuservalue(L, -2, 1);
    WorldBinding::keepHelper(L, 1, -1);
    return 1;
}

int Boat3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedBoat>(L, 1).helper.destroy();
    lua_getiuservalue(L, 1, 1);
    lua_rawgeti(L, -1, kWorldSlot);
    WorldBinding::releaseHelper(L, -1, 1);
    return 0;
}

int Boat3DBinding::isValid(lua_State* L) {
    const ScriptedBoat& scripted = lua::Userdata::check<ScriptedBoat>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

template <float Boat3DBinding::Boat::Input::* Field> int Boat3DBinding::getInput(lua_State* L) {
    lua::Stack::push(L, check(L).getInput().*Field);
    return 1;
}

template <float Boat3DBinding::Boat::Input::* Field> int Boat3DBinding::setInput(lua_State* L) {
    Boat& boat = check(L);
    Boat::Input input = boat.getInput();
    input.*Field = lua::Stack::read<float>(L, 3);
    boat.setInput(input);
    return 0;
}

int Boat3DBinding::isInWater(lua_State* L) {
    lua::Stack::push(L, check(L).isInWater());
    return 1;
}

template <int Slot> int Boat3DBinding::getSlot(lua_State* L) {
    static_cast<void>(check(L));
    lua_getiuservalue(L, 1, 1);
    lua_rawgeti(L, -1, Slot);
    return 1;
}

void Boat3DBinding::install(lua_State* L) {
    using Input = Boat::Input;
    lua::ClassBuilder<ScriptedBoat>(L).function("destroy", &lua::Binding::native<&destroy>).property("valid", &isValid).property("forward", &lua::Binding::native<&getInput<&Input::forward>>, &lua::Binding::native<&setInput<&Input::forward>>).property("right", &lua::Binding::native<&getInput<&Input::right>>, &lua::Binding::native<&setInput<&Input::right>>).property("inWater", &lua::Binding::native<&isInWater>).property("body", &lua::Binding::native<&getSlot<kBodySlot>>).property("water", &lua::Binding::native<&getSlot<kWaterSlot>>).install();
}

} // namespace haylen::lua::physics3d
