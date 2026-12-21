#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/input/Gamepads.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::input {

// Installs the `VirtualGamepad` class of `haylen.input` with `input.addGamepad`, a gamepad that the app writes once in every frame and reads as any gamepad, such as the controller of a remote control over the network or of a tutorial that plays by itself.
class VirtualGamepadBinding final {
  public:
    // The virtual gamepad that Lua holds.
    struct Handle {
        std::uint64_t id = 0;
    };

    static void install(lua_State* L);

    // Sets the functions of virtual gamepads on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kAddOptions{"name", "labels", "onRumble", "owner"};
    static constexpr std::array<std::string_view, 2> kStateFields{"buttons", "axes"};

    [[nodiscard]] static haylen::input::Gamepads& getGamepads(lua_State* L);
    [[nodiscard]] static std::uint64_t requireGamepad(lua_State* L);
    static void readButtons(lua_State* L, haylen::input::Gamepads::State& state);
    static void readAxes(lua_State* L, haylen::input::Gamepads::State& state);

    static int addGamepad(lua_State* L);
    static int write(lua_State* L);
    static int remove(lua_State* L);
    static int index(lua_State* L);
};

} // namespace haylen::lua::input

namespace haylen::lua {

template <> struct Type<lua::input::VirtualGamepadBinding::Handle> {
    static constexpr const char* kName = "haylen.VirtualGamepad";
    using Storage = lua::input::VirtualGamepadBinding::Handle;
};

} // namespace haylen::lua
