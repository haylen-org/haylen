#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/2d/animation/StateGraph.hpp"
#include "haylen/2d/animation/StateGraphPlayer.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation2d::StateGraph> {
    static constexpr const char* kName = "haylen.StateGraph";
    using Storage = std::shared_ptr<haylen::animation2d::StateGraph>;
};

template <> struct Type<haylen::animation2d::StateGraphPlayer> {
    static constexpr const char* kName = "haylen.StateGraphPlayer";
    using Storage = std::shared_ptr<haylen::animation2d::StateGraphPlayer>;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `StateGraph` and `StateGraphPlayer` classes of `haylen.animation2d`.
class StateGraphBinding final {
  public:
    static void install(lua_State* L);

    // Creates a graph with `animation2d.newStateGraph(description)`, from a table or the package path of a JSON file.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kPlayerFields{"sprite", "track"};

    // The state of the Lua call that moves a player, where its listeners run.
    inline static lua_State* moving = nullptr;

    template <typename Move> static void move(lua_State* L, Move&& body);

    // A listener that a player calls while Lua moves it runs on that call with the arguments, so its error reaches its caller, and otherwise the main thread reports the error.
    template <typename... Arguments> static void notify(const lua::Owners::Function& function, lua_State* main, const Arguments&... arguments) {
        if (moving != nullptr) {
            call(function, moving, false, arguments...);
            return;
        }

        lua::Runtime::runReporting(main, [&] { call(function, main, true, arguments...); });
    }

    template <typename... Arguments> static void call(const lua::Owners::Function& function, lua_State* state, bool reported, const Arguments&... arguments) {
        if (!function.push(state)) {
            return;
        }

        (lua::Stack::push(state, arguments), ...);
        if (reported) {
            lua::Runtime::protectedCall(state, sizeof...(Arguments), 0);
            return;
        }

        lua_call(state, sizeof...(Arguments), 0);
    }

    static int states(lua_State* L);
    static int parameters(lua_State* L);
    static int newPlayer(lua_State* L);

    static int set(lua_State* L);
    static int get(lua_State* L);
    static int trigger(lua_State* L);
    static int update(lua_State* L);
    static int enter(lua_State* L);
    static int state(lua_State* L);
    static int stateTime(lua_State* L);
    static int animation(lua_State* L);
    static int on(lua_State* L);
};

} // namespace haylen::lua::animation2d
