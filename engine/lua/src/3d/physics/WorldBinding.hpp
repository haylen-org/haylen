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

  private:
    // The events of a world, which `world:on` connects to and `world:step` reports in this order once the world advanced.
    enum class Event : std::uint8_t {
        JointBreak,
    };

    static constexpr std::array<std::pair<std::string_view, Event>, 1> kEventNames{{
        {"jointBreak", Event::JointBreak},
    }};

    // Returns the live world of the first argument, and raises an error once it was destroyed.
    [[nodiscard]] static haylen::physics3d::World& check(lua_State* L);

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

    // Reads the list of bodies at the stack index, and the float buffer after it from the position that follows it.
    [[nodiscard]] static std::vector<haylen::physics3d::Body> readBodies(lua_State* L, int index);
    [[nodiscard]] static std::span<float> readTransformValues(lua_State* L, int index);

    static int step(lua_State* L);
    static int addBody(lua_State* L);
    static int addJoint(lua_State* L);
    static int on(lua_State* L);

    // Returns the events of the world at the index.
    [[nodiscard]] static lua::ObjectEvents& getEvents(lua_State* L, int worldIndex);

    // Calls the listeners of `jointBreak` for each joint that the last step broke, with a copy of the breaks, since a listener may step the world again.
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
    static int getBackend(lua_State* L);
    static int getBodyCount(lua_State* L);
    static int getActiveBodyCount(lua_State* L);
};

} // namespace haylen::lua::physics3d
