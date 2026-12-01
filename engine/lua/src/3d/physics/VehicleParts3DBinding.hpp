#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "3d/physics/BodyBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/ScriptedHelper3D.hpp"
#include "3d/physics/WorldBinding.hpp"
#include "haylen/3d/physics/VehicleEngine3D.hpp"
#include "haylen/3d/physics/VehicleGearbox3D.hpp"
#include "haylen/3d/physics/VehicleWheelState3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::VehicleGearbox3D::Mode> {
    static std::optional<haylen::physics3d::VehicleGearbox3D::Mode> fromName(std::string_view name) {
        return haylen::physics3d::VehicleGearbox3D::modeFromName(name);
    }
    static std::string_view name(haylen::physics3d::VehicleGearbox3D::Mode value) {
        return haylen::physics3d::VehicleGearbox3D::modeName(value);
    }
};

} // namespace haylen::core

namespace haylen::lua::physics3d {

// The parts that the vehicles of `haylen.physics3d` share in Lua: the options of the chassis, of every wheel, of the engine and of the gearbox, lists of numbers, the tables of the states of wheels and the members that every vehicle has, for the scripted helper of each vehicle type.
class VehicleParts3DBinding final {
  public:
    // The option keys of the chassis that every vehicle has.
    static constexpr std::array<std::string_view, 10> kChassisFields{"shape", "position", "rotation", "mass", "centerOfMass", "category", "mask", "up", "forward", "maxPitchRollAngle"};

    // The keys of a wheel that every wheel has.
    static constexpr std::array<std::string_view, 10> kWheelFields{"position", "suspensionDirection", "up", "forward", "suspensionMinLength", "suspensionMaxLength", "suspensionFrequency", "suspensionDamping", "radius", "width"};

    // Reads the options of the chassis of the options table at index, which needs `shape`.
    template <typename Options> static void readChassis(lua_State* L, int index, Options& options) {
        if (lua_getfield(L, index, "shape") == LUA_TNIL) {
            luaL_error(L, "A 3D vehicle needs the option \"shape\", the shape of its chassis, such as \"physics3d.newBox({1.8, 0.8, 4.2})\".");
        }

        options.shape = CollisionShape3DBinding::check(L, -1);
        lua_pop(L, 1);
        lua::Table::readField(L, index, "position", options.position);
        lua::Table::readField(L, index, "rotation", options.rotation);
        lua::Table::readField(L, index, "mass", options.mass);
        if (lua_getfield(L, index, "centerOfMass") != LUA_TNIL) {
            options.centerOfMass = lua::Stack::read<haylen::math::Vec3>(L, -1);
        }

        lua_pop(L, 1);
        if (lua_getfield(L, index, "category") != LUA_TNIL) {
            options.category = BodyBinding::readCategories(L, -1, "a 3D vehicle", "category");
        }

        lua_pop(L, 1);
        if (lua_getfield(L, index, "mask") != LUA_TNIL) {
            options.mask = BodyBinding::readCategories(L, -1, "a 3D vehicle", "mask");
        }

        lua_pop(L, 1);
        lua::Table::readField(L, index, "up", options.up);
        lua::Table::readField(L, index, "forward", options.forward);
        lua::Table::readField(L, index, "maxPitchRollAngle", options.maxPitchRollAngle);
    }

    // Reads the keys that every wheel has from the wheel table at index.
    template <typename Wheel> static void readWheel(lua_State* L, int index, Wheel& wheel) {
        lua::Table::readField(L, index, "position", wheel.position);
        lua::Table::readField(L, index, "suspensionDirection", wheel.suspensionDirection);
        lua::Table::readField(L, index, "up", wheel.up);
        lua::Table::readField(L, index, "forward", wheel.forward);
        lua::Table::readField(L, index, "suspensionMinLength", wheel.suspensionMinLength);
        lua::Table::readField(L, index, "suspensionMaxLength", wheel.suspensionMaxLength);
        lua::Table::readField(L, index, "suspensionFrequency", wheel.suspensionFrequency);
        lua::Table::readField(L, index, "suspensionDamping", wheel.suspensionDamping);
        lua::Table::readField(L, index, "radius", wheel.radius);
        lua::Table::readField(L, index, "width", wheel.width);
    }

    // Pushes the list `wheels` of the options at index, which a vehicle needs, and returns its length.
    static lua_Integer pushWheels(lua_State* L, int index);

    // Reads the optional table `engine` or `gearbox` of the options at index into the part.
    static void readEngine(lua_State* L, int index, haylen::physics3d::VehicleEngine3D& engine);
    static void readGearbox(lua_State* L, int index, haylen::physics3d::VehicleGearbox3D& gearbox);

    // Reads a list of numbers of the table at index under the field.
    static void readNumbers(lua_State* L, int index, const char* field, std::vector<float>& numbers);

    // Reads the place of a wheel in a list, counted from 1, as an index counted from 0, which the vehicle checks, and `false` as no wheel where the target takes none.
    static void readWheelIndex(lua_State* L, int index, const char* field, std::size_t& wheel);
    static void readWheelIndex(lua_State* L, int index, const char* field, std::optional<std::size_t>& wheel);

    // Pushes `{position, rotation, contact, ground, contactPoint, contactNormal, suspensionLength, angularVelocity, steerAngle, longitudinalSlip, lateralSlip}`, with the bodies of the world object at the index.
    static void pushWheel(lua_State* L, int worldIndex, const haylen::physics3d::VehicleWheelState3D& wheel);

    // Returns the vehicle of the scripted helper at index 1, and raises an error once it or its world was destroyed.
    template <typename Vehicle> [[nodiscard]] static Vehicle& check(lua_State* L) {
        ScriptedHelper3D<Vehicle>& scripted = lua::Userdata::check<ScriptedHelper3D<Vehicle>>(L, 1);
        if (scripted.world->isDestroyed()) {
            luaL_error(L, "The 3D physics world of the vehicle was destroyed.");
        }

        if (!scripted.helper.isValid()) {
            luaL_error(L, "The 3D vehicle was destroyed.");
        }

        return scripted.helper;
    }

    // Returns the state of the wheel at the place `wheel(index)`, counted from 1.
    template <typename Vehicle> static int wheel(lua_State* L) {
        Vehicle& vehicle = check<Vehicle>(L);
        const lua_Integer place = luaL_checkinteger(L, 2);
        luaL_argcheck(L, place >= 1 && static_cast<std::size_t>(place) <= vehicle.getWheelCount(), 2, "the wheel index is outside the vehicle");
        const haylen::physics3d::VehicleWheelState3D state = vehicle.getWheel(static_cast<std::size_t>(place - 1));
        lua_getiuservalue(L, 1, 1);
        pushWheel(L, -1, state);
        lua_remove(L, -2);
        return 1;
    }

    template <typename Vehicle> static int destroy(lua_State* L) {
        lua::Userdata::check<ScriptedHelper3D<Vehicle>>(L, 1).helper.destroy();
        lua_getiuservalue(L, 1, 1);
        WorldBinding::releaseHelper(L, -1, 1);
        return 0;
    }

    template <typename Vehicle> static int isValid(lua_State* L) {
        const ScriptedHelper3D<Vehicle>& scripted = lua::Userdata::check<ScriptedHelper3D<Vehicle>>(L, 1);
        lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
        return 1;
    }

    template <typename Vehicle, float Vehicle::Input::* Field> static int getInput(lua_State* L) {
        lua::Stack::push(L, check<Vehicle>(L).getInput().*Field);
        return 1;
    }

    template <typename Vehicle, float Vehicle::Input::* Field> static int setInput(lua_State* L) {
        Vehicle& vehicle = check<Vehicle>(L);
        typename Vehicle::Input input = vehicle.getInput();
        input.*Field = lua::Stack::read<float>(L, 3);
        vehicle.setInput(input);
        return 0;
    }

    template <typename Vehicle> static int getRPM(lua_State* L) {
        lua::Stack::push(L, check<Vehicle>(L).getEngineRPM());
        return 1;
    }

    template <typename Vehicle> static int getGear(lua_State* L) {
        lua_pushinteger(L, check<Vehicle>(L).getGear());
        return 1;
    }

    template <typename Vehicle> static int setGear(lua_State* L) {
        check<Vehicle>(L).setGear(static_cast<int>(luaL_checkinteger(L, 3)));
        return 0;
    }

    template <typename Vehicle> static int getWheelCount(lua_State* L) {
        lua_pushinteger(L, static_cast<lua_Integer>(check<Vehicle>(L).getWheelCount()));
        return 1;
    }

    template <typename Vehicle> static int getBody(lua_State* L) {
        const haylen::physics3d::Body body = check<Vehicle>(L).getBody();
        lua_getiuservalue(L, 1, 1);
        Physics3DBinding::pushBody(L, -1, body);
        lua_remove(L, -2);
        return 1;
    }

  private:
    static constexpr std::array<std::string_view, 5> kEngineFields{"maxTorque", "minRPM", "maxRPM", "inertia", "angularDamping"};
    static constexpr std::array<std::string_view, 9> kGearboxFields{"mode", "gearRatios", "reverseGearRatios", "switchTime", "clutchReleaseTime", "switchLatency", "shiftUpRPM", "shiftDownRPM", "clutchStrength"};
};

} // namespace haylen::lua::physics3d
