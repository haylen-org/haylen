#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/ai/StateMachine.hpp"
#include "haylen/core/EnumTable.hpp"

struct lua_State;

namespace haylen::lua::ai {

// Installs `haylen.ai` with the `StateMachine` class, whose states are Lua tables of `enter`, `update` and `exit` functions, and the behavior trees, utility selectors and influence maps of the other AI bindings.
class AiBinding final {
  public:
    // The events of a state machine, which `machine:on(event, listener, options)` hears.
    enum class MachineEvent : std::uint8_t {
        StateChanged,
    };

    // A state machine created from Lua. Its callbacks run on whichever Lua thread is inside a machine method, with the machine at stack index 1.
    struct Scripted {
        haylen::ai::StateMachine machine;
        lua_State* caller = nullptr;
        int changesInProgress = 0;
    };

    static void install(lua_State* L);

  private:
    class CallerScope;

    // Pushes `states[name][callback]` and returns `true`, or leaves the stack unchanged when the state has no such function.
    [[nodiscard]] static bool pushStateFunction(lua_State* L, const std::string& name, const char* callback);
    static void enterState(Scripted& self, const std::string& name);
    static void callState(Scripted& self, const std::string& name, const char* callback, const float* deltaSeconds);
    static void pushName(lua_State* L, const std::string& name);
    static void dispatchChange(Scripted& self, std::string_view from, std::string_view to);

    static int newStateMachine(lua_State* L);
    static int machineChange(lua_State* L);
    static int machineUpdate(lua_State* L);
    static int machineHas(lua_State* L);
    static int machineCurrent(lua_State* L);
    static int machinePrevious(lua_State* L);
    static int machineElapsed(lua_State* L);
    static int machineOn(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::ai

namespace haylen::core {

template <> struct EnumNames<haylen::lua::ai::AiBinding::MachineEvent> : EnumTable<haylen::lua::ai::AiBinding::MachineEvent> {
    static constexpr std::array<Entry, 1> kNames{{
        {"stateChanged", Value::StateChanged},
    }};
};

} // namespace haylen::core
