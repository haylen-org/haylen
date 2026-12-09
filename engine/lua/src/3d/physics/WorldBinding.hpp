#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "3d/physics/Physics3DBinding.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/lua/ObjectEvents.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

// Installs the `PhysicsWorld3D` class of `haylen.physics3d`.
class WorldBinding final {
  public:
    static void install(lua_State* L);

    // Gives the Lua world object at the index its state table, which keeps the data of its bodies.
    static void resetState(lua_State* L, int index);

    // Returns the live world of the first argument, and raises an error once it was destroyed.
    [[nodiscard]] static haylen::physics3d::World& check(lua_State* L);

    // The world object at the index keeps the helper object at the other index, such as a force field or a vehicle, until `releaseHelper` or the end of the world, so a helper acts while the app keeps no handle of it.
    static void keepHelper(lua_State* L, int worldIndex, int helperIndex);
    static void releaseHelper(lua_State* L, int worldIndex, int helperIndex);

  private:
    // The events of a world, which `world:on` connects to and `world:step` reports in this order once the world advanced.
    enum class Event : std::uint8_t {
        ContactBegin,
        ContactPersist,
        ContactEnd,
        ContactHit,
        SensorBegin,
        SensorEnd,
        BodyWake,
        BodySleep,
        JointBreak,
    };

    static constexpr std::array<std::pair<std::string_view, Event>, 9> kEventNames{{
        {"contactBegin", Event::ContactBegin},
        {"contactPersist", Event::ContactPersist},
        {"contactEnd", Event::ContactEnd},
        {"hit", Event::ContactHit},
        {"sensorBegin", Event::SensorBegin},
        {"sensorEnd", Event::SensorEnd},
        {"bodyWake", Event::BodyWake},
        {"bodySleep", Event::BodySleep},
        {"jointBreak", Event::JointBreak},
    }};

    // A property that reads a getter of the world.
    template <auto Getter> static int get(lua_State* L) {
        lua::Stack::push(L, (check(L).*Getter)());
        return 1;
    }

    // A property that writes a setter of the world with the value after the key.
    template <auto Setter, typename Value> static int set(lua_State* L) {
        (check(L).*Setter)(lua::Stack::read<Value>(L, 3));
        return 0;
    }

    // A property that reads a limit the world was made with.
    template <auto Field> static int getLimit(lua_State* L) {
        lua::Stack::push(L, check(L).getSettings().*Field);
        return 1;
    }

    // Drops the data of the bodies that the world saw go since the last step.
    static void releaseDestroyedData(lua_State* L, int worldIndex);

    // Reads the list of bodies at the stack index into the bodies that every call reuses, so a call in every frame allocates nothing once the list stopped growing, and the float buffer after it from the position that follows it.
    [[nodiscard]] static std::span<const haylen::physics3d::Body> readBodies(lua_State* L, int index);
    [[nodiscard]] static std::span<float> readTransformValues(lua_State* L, int index);

    static int step(lua_State* L);

    // Returns the step hooks of Lua of the world at the index.
    [[nodiscard]] static ScriptedStepHooks3D& getStepHooks(lua_State* L, int worldIndex);

    // Runs the hooks of the phase that the world held when the phase began, except those removed since, and drops those whose owner is gone.
    static void runStepHooks(lua_State* L, int worldIndex, haylen::physics3d::World::StepPhase phase, float seconds);
    static int addStepHook(lua_State* L);
    static int removeStepHook(lua_State* L);
    static int addBody(lua_State* L);
    static int addJoint(lua_State* L);
    static int on(lua_State* L);

    // Returns the events of the world at the index.
    [[nodiscard]] static lua::ObjectEvents& getEvents(lua_State* L, int worldIndex);

    // Pushes a body of the world at the index, or `nil` once the body is gone.
    static void pushBodyOrNil(lua_State* L, int worldIndex, const haylen::physics3d::Body& body);
    static void pushContact(lua_State* L, const haylen::physics3d::ContactEvent3D& contact);

    // Calls the listeners of the events of the last step, each with a copy of its events, since a listener may step the world again.
    static void dispatchEvents(lua_State* L, int worldIndex);
    static void dispatchContacts(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics3d::ContactEvent3D>& events);
    static void dispatchSensors(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics3d::SensorEvent3D>& events);
    static void dispatchBodies(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics3d::Body>& bodies);

    // Calls the listeners of `jointBreak` for each joint that the last step broke.
    static void dispatchJointBreaks(lua_State* L, int worldIndex);
    static int readTransforms(lua_State* L);
    static int writeTransforms(lua_State* L);
    static int isInterpolating(lua_State* L);
    static int hasEnhancedInternalEdgeRemoval(lua_State* L);
    static int setEnhancedInternalEdgeRemoval(lua_State* L);
    static int destroy(lua_State* L);
    static int isDestroyed(lua_State* L);
    static int stats(lua_State* L);
    static int stateHash(lua_State* L);
    static int saveState(lua_State* L);
    static int restoreState(lua_State* L);
    static int getBackend(lua_State* L);
    static int getBodyCount(lua_State* L);
    static int getActiveBodyCount(lua_State* L);

    // The bodies of the last list that a call read, which the frame thread reuses.
    inline static std::vector<haylen::physics3d::Body> listedBodies;
};

} // namespace haylen::lua::physics3d
