#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "3d/physics/Physics3DBinding.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/lua/ObjectEvents.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

// Installs the `PhysicsWorld3D` class of `haylen.physics3d`.
class PhysicsWorld3DBinding final {
  public:
    // The events of a world, which `world:on` connects to and `world:step` reports in this order once the world advanced, and `destroyed` once the world ended.
    enum class Event : std::uint8_t {
        ContactBegin,
        ContactPersist,
        ContactEnd,
        Hit,
        SensorBegin,
        SensorEnd,
        BodyWake,
        BodySleep,
        JointBreak,
        Destroyed,
    };

    static void install(lua_State* L);

    // Ties the world object at the index to its Lua state, so the listeners of `destroyed` hear the world end however it ends, such as with its owner, in the frame after it ended, and never once the object or its state is gone.
    static void follow(lua_State* L, int index);

    // Gives the Lua world object at the index its state table, which keeps the data of its bodies.
    static void resetState(lua_State* L, int index);

    // Returns the live world of the first argument, and raises an error once it was destroyed.
    [[nodiscard]] static haylen::physics3d::PhysicsWorld3D& check(lua_State* L);

    // Drops the data of the bodies that the world at the index saw go, and ends the helpers and the senses that cannot act without them. A body ends through its `destroy`, and also with its owner, in a fracture or in C++, so every step calls it too.
    static void releaseDestroyedBodies(lua_State* L, int worldIndex);

    // Pushes a contact as `{point, normal, speed, tangentImpulse, points}`, whose `point` is its first point, or `nil` without points.
    static void pushContact(lua_State* L, const haylen::physics3d::ContactEvent3D& contact);

  private:
    static constexpr std::array<std::string_view, 1> kReadFields{"interpolated"};
    [[nodiscard]] static bool readInterpolated(lua_State* L, int index);
    // The world objects of the state by the address of their world, held weakly, so a world that ended finds the object of its listeners.
    static constexpr const char* kWorlds = "haylen.physicsWorlds3D";

    // The world that `world:destroy` ends, whose listeners that call hears itself, so their errors reach its caller.
    inline static const haylen::physics3d::PhysicsWorld3D* destroying = nullptr;

    // Posts the listeners of `destroyed` of a world that ended in C++ to the next poll of the frame, once the world finished ending.
    static void postDestroyed(haylen::core::Lifetime lifetime, haylen::core::JobSystem& jobs, lua_State* main, const std::weak_ptr<haylen::physics3d::PhysicsWorld3D>& world);
    static void announceDestroyed(lua_State* main, const std::weak_ptr<haylen::physics3d::PhysicsWorld3D>& world);
    static int callDestroyed(lua_State* L);

    // Lets go of the helpers of the world at the index, which ended, ends its senses and calls the listeners of `destroyed`.
    static void endObjects(lua_State* L, int worldIndex);
    static void dispatchDestroyed(lua_State* L, int worldIndex);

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

    // Reads the list of bodies of the world at the stack index in place, and the float buffer after it from the position that follows it.
    [[nodiscard]] static std::span<const haylen::physics3d::Body3D> readBodies(lua_State* L, int index);
    [[nodiscard]] static std::span<float> readTransformValues(lua_State* L, int index);

    static int newBodyList(lua_State* L);

    static int step(lua_State* L);

    // Returns the step hooks of Lua of the world at the index.
    [[nodiscard]] static lua::ScriptedStepHooks<haylen::physics3d::PhysicsWorld3D::StepPhase>& getStepHooks(lua_State* L, int worldIndex);

    // Returns the step hooks of Lua of the world at the index, or null once the world was destroyed.
    [[nodiscard]] static lua::ScriptedStepHooks<haylen::physics3d::PhysicsWorld3D::StepPhase>* findStepHooks(lua_State* L, int worldIndex);
    static int addStepHook(lua_State* L);
    static int addBody(lua_State* L);
    static int addJoint(lua_State* L);
    static int on(lua_State* L);

    // Returns the events of the world at the index.
    [[nodiscard]] static lua::ObjectEvents& getEvents(lua_State* L, int worldIndex);

    // Pushes a body of the world at the index, or `nil` once the body is gone.
    static void pushBodyOrNil(lua_State* L, int worldIndex, const haylen::physics3d::Body3D& body);

    // Calls the listeners of the events of the last step, each with a copy of its events, since a listener may step the world again.
    static void dispatchEvents(lua_State* L, int worldIndex);
    static void dispatchContacts(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics3d::ContactEvent3D>& events);
    static void dispatchSensors(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics3d::SensorEvent3D>& events);
    static void dispatchBodies(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics3d::Body3D>& bodies);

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
    static int save(lua_State* L);
    static int restore(lua_State* L);
    static int encode(lua_State* L);
    static int decode(lua_State* L);
    static int getBackend(lua_State* L);
    static int getCapabilities(lua_State* L);
    static int getBodyCount(lua_State* L);
    static int getActiveBodyCount(lua_State* L);
};

} // namespace haylen::lua::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::lua::physics3d::PhysicsWorld3DBinding::Event> : EnumTable<haylen::lua::physics3d::PhysicsWorld3DBinding::Event> {
    static constexpr std::array<Entry, 10> kNames{{
        {"contactBegin", Value::ContactBegin},
        {"contactPersist", Value::ContactPersist},
        {"contactEnd", Value::ContactEnd},
        {"hit", Value::Hit},
        {"sensorBegin", Value::SensorBegin},
        {"sensorEnd", Value::SensorEnd},
        {"bodyWake", Value::BodyWake},
        {"bodySleep", Value::BodySleep},
        {"jointBreak", Value::JointBreak},
        {"destroyed", Value::Destroyed},
    }};
};

} // namespace haylen::core
