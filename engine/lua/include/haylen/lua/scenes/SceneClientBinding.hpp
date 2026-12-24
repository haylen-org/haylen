// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e83d2a7ef6955d72bf85c5a56ce4b9c9475344235433bf917da55192ca033df5`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/scenes/SceneClient.hpp"

namespace haylen::lua::scenes {

// The client of the interface `haylen.scenes.Scene` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A scene that its maker built whole with its hooks, such as a scene of scripts, which a service of scenes puts on its stack or preloads. The service of the engine takes back the scenes that the engine lends as they are.
class SceneClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.scenes.Scene";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::scenes
