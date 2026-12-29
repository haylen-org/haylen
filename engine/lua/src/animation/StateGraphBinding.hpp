#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation::StateGraph> {
    static constexpr const char* kName = "haylen.StateGraph";
    using Storage = std::shared_ptr<haylen::animation::StateGraph>;
};

template <> struct Type<haylen::animation::StateGraphPlayer> {
    static constexpr const char* kName = "haylen.StateGraphPlayer";
    using Storage = std::shared_ptr<haylen::animation::StateGraphPlayer>;
};

} // namespace haylen::lua

namespace haylen::lua::animation {

// Installs `haylen.animation` with the `StateGraph` and `StateGraphPlayer` classes, which the animation objects of both dimensions play.
class StateGraphBinding final {
  public:
    // What `player:on` listens to.
    enum class Event : std::uint8_t {
        StateChanged,
        Update,
    };

    // Makes the target of a state graph player from the animation object at the index `object` and the options of `graph:newPlayer(object, options)` at the index `options`.
    using MakeTarget = std::shared_ptr<haylen::animation::StateGraphPlayer::Target> (*)(lua_State* L, int object, int options);

    // What the metatable of a class of animation objects holds in `kTargetField`, which `graph:newPlayer` finds the target of an object through.
    struct TargetMaker {
        MakeTarget make = nullptr;
    };

    static void install(lua_State* L);

    // Lets the objects of the class that the type name names, whose metatable exists, play state graphs, once `install` ran.
    static void addTarget(lua_State* L, const char* typeName, MakeTarget make);

  private:
    static constexpr const char* kTargetField = "__stateGraphTarget";

    // The state of the Lua call that moves a player, where its listeners run.
    inline static lua_State* moving = nullptr;

    template <typename Move> static void move(lua_State* L, Move&& body);

    // The states that the event `stateChanged` tells of.
    struct StateChange {
        std::string_view from;
        std::string_view to;
    };

    static void pushArgument(lua_State* L, float seconds);
    static void pushArgument(lua_State* L, const StateChange& change);

    // A listener that a player calls while Lua moves it runs on that call with the argument, so its error reaches its caller, and otherwise the main thread reports the error.
    template <typename Argument> static void notify(const lua::Owners::Function& function, lua_State* main, const Argument& argument) {
        if (moving != nullptr) {
            call(function, moving, false, argument);
            return;
        }

        lua::Runtime::runReporting(main, [&] { call(function, main, true, argument); });
    }

    template <typename Argument> static void call(const lua::Owners::Function& function, lua_State* state, bool reported, const Argument& argument) {
        if (!function.push(state)) {
            return;
        }

        pushArgument(state, argument);
        if (reported) {
            lua::Runtime::protectedCall(state, 1, 0);
            return;
        }

        lua_call(state, 1, 0);
    }

    // Creates a graph with `animation.newStateGraph(description)`, from a table or the package path of a JSON file.
    static int create(lua_State* L);
    static int states(lua_State* L);
    static int parameters(lua_State* L);
    static int newPlayer(lua_State* L);

    static int set(lua_State* L);
    static int get(lua_State* L);
    static int trigger(lua_State* L);
    static int update(lua_State* L);
    static int enter(lua_State* L);
    static int travel(lua_State* L);
    static int traveling(lua_State* L);
    static int state(lua_State* L);
    static int stateTime(lua_State* L);
    static int clip(lua_State* L);
    static int on(lua_State* L);

    static int open(lua_State* L);
};

} // namespace haylen::lua::animation

namespace haylen::lua {

template <> struct Type<haylen::lua::animation::StateGraphBinding::TargetMaker> {
    static constexpr const char* kName = "haylen.StateGraphTargetMaker";
    using Storage = haylen::lua::animation::StateGraphBinding::TargetMaker;
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::lua::animation::StateGraphBinding::Event> : EnumTable<haylen::lua::animation::StateGraphBinding::Event> {
    static constexpr std::array<Entry, 2> kNames{{{"stateChanged", Value::StateChanged}, {"update", Value::Update}}};
};

} // namespace haylen::core
