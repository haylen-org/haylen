#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/SensorEvent2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/ObjectEvents.hpp"
#include "runtime/ScriptedStepHooks.hpp"

struct lua_State;

namespace haylen::lua::physics2d {

// Installs the `World2D` class of `haylen.physics2d`. The user value of a world object is its state table, which holds the listeners of its events, the data of its bodies and its step hooks of Lua.
class WorldBinding final {
  public:
    // The events of a world, which `world:on` connects to and `world:step` reports in this order once the world advanced.
    enum class Event : std::uint8_t {
        ContactBegin,
        ContactEnd,
        Hit,
        SensorBegin,
        SensorEnd,
        JointBreak,
    };

    static void install(lua_State* L);

    // Reads `{type, x, y, rotation, vx, vy, angularVelocity, linearDamping, angularDamping, gravityScale, lockX, lockY, lockRotation, bullet, continuousThreshold, fastRotation, sleepEnabled, sleepThreshold}`, where `nil` gives the defaults.
    [[nodiscard]] static haylen::physics2d::Body2D::Options readBodyOptions(lua_State* L, int index);

    // Gives the world object at `index` a new state table, without listeners, step hooks or data of its bodies.
    static void resetState(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 23> kBodyFields{"type", "shape", "sensor", "contactEvents", "hitEvents", "sensorEvents", "x", "y", "rotation", "vx", "vy", "angularVelocity", "linearDamping", "angularDamping", "gravityScale", "lockX", "lockY", "lockRotation", "bullet", "continuousThreshold", "fastRotation", "sleepEnabled", "sleepThreshold"};
    static constexpr std::array<std::string_view, 22> kJointFields{"ax", "ay", "bx", "by", "collideConnected", "enableLimit", "lower", "upper", "enableMotor", "motorSpeed", "maxMotorForce", "maxMotorTorque", "enableSpring", "hertz", "dampingRatio", "targetAngle", "targetTranslation", "axisX", "axisY", "length", "breakForce", "breakTorque"};
    static constexpr std::array<std::string_view, 2> kFilterFields{"category", "mask"};
    static constexpr std::array<std::string_view, 6> kPredictFields{"steps", "step", "radius", "gravityScale", "linearDamping", "group"};

    [[nodiscard]] static haylen::physics2d::World2D& check(lua_State* L);
    [[nodiscard]] static haylen::physics2d::Joint2D::Options readJointOptions(lua_State* L, int index);
    [[nodiscard]] static haylen::physics2d::CollisionFilter2D readQueryFilter(lua_State* L, int index);
    static void pushBodyOrNil(lua_State* L, int worldIndex, const haylen::physics2d::Body2D& body);
    [[nodiscard]] static lua::ObjectEvents& getEvents(lua_State* L, int worldIndex);
    static void releaseDestroyedData(lua_State* L, int worldIndex);

    // Returns the step hooks of Lua of the world at the index, and with `findStepHooks` null once the world was destroyed.
    [[nodiscard]] static lua::ScriptedStepHooks<haylen::physics2d::World2D::StepPhase>& getStepHooks(lua_State* L, int worldIndex);
    [[nodiscard]] static lua::ScriptedStepHooks<haylen::physics2d::World2D::StepPhase>* findStepHooks(lua_State* L, int worldIndex);
    static void dispatchContacts(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics2d::ContactEvent2D>& events);
    static void dispatchSensors(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics2d::SensorEvent2D>& events);
    static void dispatchJointBreaks(lua_State* L, int worldIndex, const std::vector<haylen::physics2d::World2D::JointBreak>& breaks);

    // Reads a list of bodies into the bodies that every call reuses, so a call in every frame allocates nothing once the list stopped growing, and the float buffer after it, whose values start at the optional one-based position after the buffer.
    [[nodiscard]] static std::span<const haylen::physics2d::Body2D> readBodies(lua_State* L, int index);
    [[nodiscard]] static std::span<float> readTransformValues(lua_State* L, int index);

    // Fills the list at index 2 with one table for each event of the last step, reusing the tables the list holds from earlier reads, and returns the count of events, so a step whose events fit the list allocates nothing.
    static int readContacts(lua_State* L, const std::vector<haylen::physics2d::ContactEvent2D>& events);
    static int readSensors(lua_State* L, const std::vector<haylen::physics2d::SensorEvent2D>& events);

    // Pushes the table at the place of the list at index 2, which it makes and keeps there the first time.
    static void pushListEntry(lua_State* L, lua_Integer place);

    // Pushes the `data` of a body from the data table of the world at index `data`, or `nil` once the body is gone.
    static void pushDataOf(lua_State* L, int data, const haylen::physics2d::Body2D& body);

    static int readContactBegins(lua_State* L);
    static int readContactEnds(lua_State* L);
    static int readHits(lua_State* L);
    static int readSensorBegins(lua_State* L);
    static int readSensorEnds(lua_State* L);
    static int addBody(lua_State* L);
    static int addJoint(lua_State* L);
    static int readTransforms(lua_State* L);
    static int writeTransforms(lua_State* L);
    static int step(lua_State* L);
    static int on(lua_State* L);
    static int addStepHook(lua_State* L);
    static int removeStepHook(lua_State* L);
    static int wakeAll(lua_State* L);
    static int destroy(lua_State* L);
    static int isDestroyed(lua_State* L);
    static int stats(lua_State* L);
    static int stateHash(lua_State* L);
    static int predictPath(lua_State* L);
    static int queryRect(lua_State* L);
    static int queryCircle(lua_State* L);
    static int queryPoint(lua_State* L);
    static int debugDraw(lua_State* L);
    static int getGravity(lua_State* L);
    static int setGravity(lua_State* L);
    static int getBodyCount(lua_State* L);
    static int getAwakeBodyCount(lua_State* L);
    static int getPixelsPerMeter(lua_State* L);
    static int getThreads(lua_State* L);
    static int isInterpolating(lua_State* L);
    static int getSubSteps(lua_State* L);
    static int setSubSteps(lua_State* L);
    static int isContinuous(lua_State* L);
    static int setContinuous(lua_State* L);
    static int isSleepEnabled(lua_State* L);
    static int setSleepEnabled(lua_State* L);
    static int getMaxSpeed(lua_State* L);
    static int setMaxSpeed(lua_State* L);
    static int getContactHertz(lua_State* L);
    static int setContactHertz(lua_State* L);
    static int getContactDampingRatio(lua_State* L);
    static int setContactDampingRatio(lua_State* L);
    static int getContactPushSpeed(lua_State* L);
    static int setContactPushSpeed(lua_State* L);
    static int getRestitutionThreshold(lua_State* L);
    static int setRestitutionThreshold(lua_State* L);
    static int getHitThreshold(lua_State* L);
    static int setHitThreshold(lua_State* L);

    // The bodies of the last list that a call read, which the frame thread reuses.
    inline static std::vector<haylen::physics2d::Body2D> listedBodies;
};

} // namespace haylen::lua::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::lua::physics2d::WorldBinding::Event> : EnumTable<haylen::lua::physics2d::WorldBinding::Event> {
    static constexpr std::array<Entry, 6> kNames{{
        {"contactBegin", Value::ContactBegin},
        {"contactEnd", Value::ContactEnd},
        {"hit", Value::Hit},
        {"sensorBegin", Value::SensorBegin},
        {"sensorEnd", Value::SensorEnd},
        {"jointBreak", Value::JointBreak},
    }};
};

} // namespace haylen::core
