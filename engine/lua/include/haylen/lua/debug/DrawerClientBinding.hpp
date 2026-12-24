// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `31d72e5c2a71aa3fe884a6969b3c98aa4e6f04402124d13d73d5d85fce71d757`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/debug/ScriptedDebugDrawProvider.hpp"

namespace haylen::lua::debug {

// The client of the interface `haylen.debug.Drawer` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A part of a debug drawing, such as the shapes of the physics worlds, which draws while its drawing is on.
class DrawerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.Drawer";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"draw", &draw},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int draw(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DrawerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto target = readDebugDebugDrawObject(L, 2, storage);
            client.draw(target);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::debug::DebugDrawClient readDebugDebugDrawObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.debug.DebugDraw", object)) {
            return haylen::debug::DebugDrawClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::debug::ScriptedDebugDrawProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.debug.DebugDraw", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::debug::DebugDrawClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.debug.DebugDraw");
        return haylen::debug::DebugDrawClient();
    }
};

} // namespace haylen::lua::debug
