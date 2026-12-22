// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0e7f08701c75943c46289f337fdbe4e262c91a839bf5bfe1ee02ee2851fccdcc`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/PreferencesClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.Preferences` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The preferences of the app, one JSON object whose keys are dotted paths into nested objects, such as `audio.volume.music`. Changes reach the disk when the app goes to the background and when it stops, on the I/O pool.
class PreferencesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.Preferences";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 10> methods{{
            {"get", &get},
            {"set", &set},
            {"remove", &remove},
            {"has", &has},
            {"getValues", &getValues},
            {"clear", &clear},
            {"isDirty", &isDirty},
            {"save", &save},
            {"load", &load},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int get(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.get(key);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int set(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.set(key, value);
            return 0;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.remove(key);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int has(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.has(key);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getValues(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getValues();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int clear(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.clear();
            return 0;
        });
        // clang-format on
    }

    static int isDirty(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isDirty();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int save(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.save();
            return 0;
        });
        // clang-format on
    }

    static int load(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.load();
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::storage
