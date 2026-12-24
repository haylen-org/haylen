#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/input/Users.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::input {

// Installs the `User` class of `haylen.input` and the functions of the module that pair the players of a local multiplayer app with their own devices.
class UserBinding final {
  public:
    // A user that Lua holds by its id, which stays valid until the user is removed or its owner ends.
    struct Handle {
        std::uint32_t id = 0;
    };

    static void install(lua_State* L);

    // Sets the functions of the users on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kUserOptions{"actions", "owner"};

    [[nodiscard]] static haylen::input::Users& getUsers(lua_State* L);
    // Returns the user of the handle at index 1 and throws for a user that was removed or whose owner ended.
    [[nodiscard]] static const haylen::input::Users::User& requireUser(lua_State* L);
    // Reads `{keyboard, mouse, gamepad, virtual, virtualPrefix}` of the table at the index, of which a user holds only what it names.
    [[nodiscard]] static haylen::input::Users::Pairing readPairing(lua_State* L, const lua::Options& fields, int index);
    static void push(lua_State* L, std::uint32_t id);

    static int addUser(lua_State* L);
    static int users(lua_State* L);
    static int gamepadUser(lua_State* L);

    static int id(lua_State* L);
    static int actions(lua_State* L);
    static int devices(lua_State* L);
    static int pair(lua_State* L);
    static int lost(lua_State* L);
    static int remove(lua_State* L);
};

} // namespace haylen::lua::input

namespace haylen::lua {

template <> struct Type<lua::input::UserBinding::Handle> {
    static constexpr const char* kName = "haylen.User";
    using Storage = lua::input::UserBinding::Handle;
};

} // namespace haylen::lua
