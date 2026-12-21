// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `eb7a577c4f510962c2b2e8b9b657539c97d999607b4a18903180a7a8dc03086a`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/WindowSizeClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.WindowSize` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The size of a window that the app may ask for on a platform without a desktop to place it on, such as a window of visionOS in the space around the person.
class WindowSizeClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.WindowSize";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"requestSize", &requestSize},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int requestSize(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowSizeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto points = haylen::lua::Stack::read<haylen::math::Vec2>(L, 2);
            client.requestSize(points);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
