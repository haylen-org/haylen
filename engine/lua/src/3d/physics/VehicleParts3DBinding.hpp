#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/VehicleEngine3D.hpp"
#include "haylen/3d/physics/VehicleGearbox3D.hpp"
#include "haylen/3d/physics/VehicleWheelState3D.hpp"
#include "haylen/core/EnumNames.hpp"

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

// The parts that the vehicles of `haylen.physics3d` share in Lua: the option tables of the engine and the gearbox, lists of numbers and the tables of the states of wheels.
class VehicleParts3DBinding final {
  public:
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

  private:
    static constexpr std::array<std::string_view, 5> kEngineFields{"maxTorque", "minRPM", "maxRPM", "inertia", "angularDamping"};
    static constexpr std::array<std::string_view, 9> kGearboxFields{"mode", "gearRatios", "reverseGearRatios", "switchTime", "clutchReleaseTime", "switchLatency", "shiftUpRPM", "shiftDownRPM", "clutchStrength"};
};

} // namespace haylen::lua::physics3d
