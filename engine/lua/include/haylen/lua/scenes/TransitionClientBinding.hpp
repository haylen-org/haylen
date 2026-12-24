// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `290072c450c7b5d0048b2dd159dfbeaf3ef38770701ed5b6da445e787f280ceb`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::lua::scenes {

// The client of the interface `haylen.scenes.Transition` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A transition that its maker built whole, the effect that draws it with the easing curve of its progress, such as a transition of scripts with an effect and a curve of its own. The service of the engine takes back the transitions that the engine lends as they are.
class TransitionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.scenes.Transition";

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
            const haylen::scenes::TransitionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::scenes
