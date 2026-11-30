#include "3d/physics/VehicleParts3DBinding.hpp"

namespace haylen::lua::physics3d {

lua_Integer VehicleParts3DBinding::pushWheels(lua_State* L, int index) {
    if (lua_getfield(L, index, "wheels") == LUA_TNIL) {
        luaL_error(L, "A 3D vehicle needs the option \"wheels\", a list of wheel tables such as {position = {0.8, -0.2, -1.4}}.");
    }

    lua::Table::requireType(L, "wheels", LUA_TTABLE);
    return static_cast<lua_Integer>(lua_rawlen(L, -1));
}

void VehicleParts3DBinding::readEngine(lua_State* L, int index, haylen::physics3d::VehicleEngine3D& engine) {
    if (lua_getfield(L, index, "engine") != LUA_TNIL) {
        lua::Table::requireType(L, "engine", LUA_TTABLE);
        lua::Table::checkFields(L, -1, {kEngineFields});
        lua::Table::readField(L, -1, "maxTorque", engine.maxTorque);
        lua::Table::readField(L, -1, "minRPM", engine.minRPM);
        lua::Table::readField(L, -1, "maxRPM", engine.maxRPM);
        lua::Table::readField(L, -1, "inertia", engine.inertia);
        lua::Table::readField(L, -1, "angularDamping", engine.angularDamping);
    }

    lua_pop(L, 1);
}

void VehicleParts3DBinding::readGearbox(lua_State* L, int index, haylen::physics3d::VehicleGearbox3D& gearbox) {
    if (lua_getfield(L, index, "gearbox") != LUA_TNIL) {
        lua::Table::requireType(L, "gearbox", LUA_TTABLE);
        lua::Table::checkFields(L, -1, {kGearboxFields});
        lua::Table::readField(L, -1, "mode", gearbox.mode);
        readNumbers(L, -1, "gearRatios", gearbox.gearRatios);
        readNumbers(L, -1, "reverseGearRatios", gearbox.reverseGearRatios);
        lua::Table::readField(L, -1, "switchTime", gearbox.switchTime);
        lua::Table::readField(L, -1, "clutchReleaseTime", gearbox.clutchReleaseTime);
        lua::Table::readField(L, -1, "switchLatency", gearbox.switchLatency);
        lua::Table::readField(L, -1, "shiftUpRPM", gearbox.shiftUpRPM);
        lua::Table::readField(L, -1, "shiftDownRPM", gearbox.shiftDownRPM);
        lua::Table::readField(L, -1, "clutchStrength", gearbox.clutchStrength);
    }

    lua_pop(L, 1);
}

void VehicleParts3DBinding::readNumbers(lua_State* L, int index, const char* field, std::vector<float>& numbers) {
    if (lua_getfield(L, index, field) != LUA_TNIL) {
        lua::Table::requireType(L, field, LUA_TTABLE);
        numbers.clear();
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, -1, item);
            lua::Table::requireItemType(L, field, item, LUA_TNUMBER);
            numbers.push_back(static_cast<float>(lua_tonumber(L, -1)));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
}

void VehicleParts3DBinding::readWheelIndex(lua_State* L, int index, const char* field, std::size_t& wheel) {
    if (lua_getfield(L, index, field) != LUA_TNIL) {
        lua::Table::requireType(L, field, LUA_TNUMBER);
        const lua_Integer place = lua_tointeger(L, -1);
        wheel = place >= 1 ? static_cast<std::size_t>(place - 1) : static_cast<std::size_t>(-1);
    }

    lua_pop(L, 1);
}

void VehicleParts3DBinding::readWheelIndex(lua_State* L, int index, const char* field, std::optional<std::size_t>& wheel) {
    if (lua_getfield(L, index, field) == LUA_TBOOLEAN && !lua_toboolean(L, -1)) {
        wheel.reset();
        lua_pop(L, 1);
        return;
    }

    lua_pop(L, 1);
    std::size_t place = wheel.value_or(0);
    readWheelIndex(L, index, field, place);
    wheel = place;
}

void VehicleParts3DBinding::pushWheel(lua_State* L, int worldIndex, const haylen::physics3d::VehicleWheelState3D& wheel) {
    const int world = lua_absindex(L, worldIndex);
    lua_createtable(L, 0, 11);
    lua::Stack::push(L, wheel.transform.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, wheel.transform.rotation);
    lua_setfield(L, -2, "rotation");
    lua::Stack::push(L, wheel.contact);
    lua_setfield(L, -2, "contact");
    if (wheel.ground) {
        Physics3DBinding::pushBody(L, world, *wheel.ground);
        lua_setfield(L, -2, "ground");
    }

    lua::Stack::push(L, wheel.contactPoint);
    lua_setfield(L, -2, "contactPoint");
    lua::Stack::push(L, wheel.contactNormal);
    lua_setfield(L, -2, "contactNormal");
    lua::Stack::push(L, wheel.suspensionLength);
    lua_setfield(L, -2, "suspensionLength");
    lua::Stack::push(L, wheel.angularVelocity);
    lua_setfield(L, -2, "angularVelocity");
    lua::Stack::push(L, wheel.steerAngle);
    lua_setfield(L, -2, "steerAngle");
    lua::Stack::push(L, wheel.longitudinalSlip);
    lua_setfield(L, -2, "longitudinalSlip");
    lua::Stack::push(L, wheel.lateralSlip);
    lua_setfield(L, -2, "lateralSlip");
}

} // namespace haylen::lua::physics3d
