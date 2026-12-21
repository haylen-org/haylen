// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4b249765bd89e0653c7f045f5405ac656c8f70a1b3808eafa29d15d6a9369932`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/SystemFontsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.SystemFonts` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The fonts of the system, which draw the characters that no font of the app holds, as the platform hands them to apps.
class SystemFontsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.SystemFonts";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 1> methods{{
            {nullptr, nullptr},
        }};
        return methods.data();
    }
};

} // namespace haylen::lua::platform
