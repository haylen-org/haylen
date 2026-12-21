// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e018ce3ead3c58d453573a9c58d83a353a4999034b61e7f28fb634cd0ed6b22d`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/platform/ScriptedScreenOpener.hpp"
#include "haylen/platform/ScreenOpenerClient.hpp"
#include "haylen/platform/ScreenOpenersClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.ScreenOpeners` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The openers of the screens of plugins that plugins add in any language that calls C, which open their screens before the screens of the platform on every platform. A screen of a plugin holds one opener at a time.
class ScreenOpenersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.ScreenOpeners";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::ScreenOpenersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto screen = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto opener = readPlatformScreenOpenerObject(L, 4, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(plugin, screen, opener, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::ScreenOpenersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto opener = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(opener);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::ScreenOpenerClient readPlatformScreenOpenerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.ScreenOpener", object)) {
            return haylen::platform::ScreenOpenerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedScreenOpener>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::ScreenOpenerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.ScreenOpener", true);
        return haylen::platform::ScreenOpenerClient();
    }
};

} // namespace haylen::lua::platform
