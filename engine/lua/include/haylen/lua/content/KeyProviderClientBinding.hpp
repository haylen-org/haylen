// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `08267745dd57a6edae1abd57df8d9a555ea8673e36e61249e42cde0d8e732ef7`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/content/KeyProviderClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::content {

// The client of the interface `haylen.content.KeyProvider` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Gives the content keys that decrypt a protected release by their IDs, such as the keys that the service of an online game gives once the player signed in. Every thread asks it, the engine wipes every key once it derived its subkeys, and no key ever reaches Lua. The engine lets the provider go once with `release`, and no call reaches it after that.
class KeyProviderClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.content.KeyProvider";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"getKeyIds", &getKeyIds},
            {"getKey", &getKey},
            {"requestKey", &requestKey},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getKeyIds(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::KeyProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto ids = haylen::lua::ContractValues::readSink(L, 2, &pushCContentKeyProviderKeyId, storage);
            client.getKeyIds(ids);
            return 0;
        });
        // clang-format on
    }

    static int getKey(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::KeyProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto id = haylen::lua::ContractValues::readBytes(L, 2, storage);
            const auto target = haylen::lua::ContractValues::readView(L, 3, storage);
            const auto result = client.getKey(id, target);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int requestKey(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::KeyProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto id = haylen::lua::ContractValues::readBytes(L, 2, storage);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCContentKeyProviderAnswer);
            client.requestKey(id, done);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::KeyProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }

    static void pushCContentKeyProviderAnswer(lua_State* L, const void* value) {
        pushContentKeyProviderAnswer(L, haylen::content::KeyProviderClient::Answer::fromC(*static_cast<const HaylenContentKeyProviderAnswer*>(value)));
    }

    static void pushCContentKeyProviderKeyId(lua_State* L, const void* value) {
        pushContentKeyProviderKeyId(L, haylen::content::KeyProviderClient::KeyId::fromC(*static_cast<const HaylenContentKeyProviderKeyId*>(value)));
    }

    static void pushContentKeyProviderAnswer(lua_State* L, const haylen::content::KeyProviderClient::Answer& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.given);
        lua_setfield(L, -2, "given");
    }

    static void pushContentKeyProviderKeyId(lua_State* L, const haylen::content::KeyProviderClient::KeyId& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::ContractValues::pushBytes(L, value.id);
        lua_setfield(L, -2, "id");
    }
};

} // namespace haylen::lua::content
