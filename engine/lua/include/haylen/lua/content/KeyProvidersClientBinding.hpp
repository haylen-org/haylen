// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6027a11ed9ffde36ee0472d96aaa81a678bc78b624283e49a9f9870d3455dcd8`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/content/KeyProviderClient.hpp"
#include "haylen/content/KeyProvidersClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::content {

// The client of the service `haylen.content.KeyProviders` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The providers of content keys that plugins of the process add, which every protected release of the process asks after the keys that the bootstrap of the release build compiles in, so a plugin of the process that starts before the first app gives the keys that open its release.
class KeyProvidersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.content.KeyProviders";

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
            const haylen::content::KeyProvidersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto provider = readContentKeyProviderObject(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.add(provider, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::KeyProvidersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto provider = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(provider);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::content::KeyProviderClient readContentKeyProviderObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.content.KeyProvider", object)) {
            return haylen::content::KeyProviderClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.content.KeyProvider", false);
        return haylen::content::KeyProviderClient();
    }
};

} // namespace haylen::lua::content
