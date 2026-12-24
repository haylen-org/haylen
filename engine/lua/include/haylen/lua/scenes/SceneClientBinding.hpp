// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b59eac575fcfb1c0b726fad2449a9cfb34c0bd6ef7a4b50a2db6625c0b2cd8ac`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/scenes/SceneClient.hpp"

namespace haylen::lua::scenes {

// The client of the interface `haylen.scenes.Scene` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A scene that its maker built whole with its hooks, such as a scene of scripts, which a service of scenes puts on its stack or preloads. The service of the engine runs the scenes that the engine lends, those of scripts and those that `Scenes.makeScene` makes of the types that plugins add, and refuses any other with `unsupported`.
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
