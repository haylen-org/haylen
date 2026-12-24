// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d591317445a2daad9c918264f7c2d2dad54fb9c51db4194f5f8b8c3bf94baff0`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/content/DownloadsClient.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::content {

// The client of the service `haylen.content.Downloads` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The content that the app downloads: whether an asset is on the device, the assets to bring before a level needs them, and the updates of the content, such as for a screen of a plugin that shows the downloads.
class DownloadsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.content.Downloads";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"getState", &getState},
            {"isLocal", &isLocal},
            {"isGroupLocal", &isGroupLocal},
            {"prefetch", &prefetch},
            {"check", &check},
            {"download", &download},
            {"apply", &apply},
            {"cancel", &cancel},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::DownloadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getState();
            pushContentDownloadsState(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isLocal(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::DownloadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.isLocal(path);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isGroupLocal(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::DownloadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto group = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.isGroupLocal(group);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int prefetch(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::DownloadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto paths = readStringList(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto finished = haylen::lua::ContractValues::readCallback(L, 4, &pushCContentDownloadsFinished, storage);
            storage.handCallbacks();
            client.prefetch(paths, owner, finished);
            return 0;
        });
        // clang-format on
    }

    static int check(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::DownloadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto checked = haylen::lua::ContractValues::readCallback(L, 3, &pushCContentDownloadsChecked, storage);
            storage.handCallbacks();
            client.check(owner, checked);
            return 0;
        });
        // clang-format on
    }

    static int download(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::DownloadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto finished = haylen::lua::ContractValues::readCallback(L, 3, &pushCContentDownloadsFinished, storage);
            storage.handCallbacks();
            client.download(owner, finished);
            return 0;
        });
        // clang-format on
    }

    static int apply(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::DownloadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.apply();
            return 0;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::content::DownloadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.cancel();
            return 0;
        });
        // clang-format on
    }

    static void pushCContentDownloadsChecked(lua_State* L, const void* value) {
        pushContentDownloadsChecked(L, haylen::content::DownloadsClient::Checked::fromC(*static_cast<const HaylenContentDownloadsChecked*>(value)));
    }

    static void pushCContentDownloadsFinished(lua_State* L, const void* value) {
        pushContentDownloadsFinished(L, haylen::content::DownloadsClient::Finished::fromC(*static_cast<const HaylenContentDownloadsFinished*>(value)));
    }

    static void pushContentDownloadsChecked(lua_State* L, const haylen::content::DownloadsClient::Checked& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.available);
        lua_setfield(L, -2, "available");
        haylen::lua::Stack::push(L, value.generation);
        lua_setfield(L, -2, "generation");
        haylen::lua::Stack::push(L, value.downloadBytes);
        lua_setfield(L, -2, "downloadBytes");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushContentDownloadsFinished(lua_State* L, const haylen::content::DownloadsClient::Finished& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushContentDownloadsState(lua_State* L, const haylen::content::DownloadsClient::State& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.status);
        lua_setfield(L, -2, "status");
        haylen::lua::Stack::push(L, value.generation);
        lua_setfield(L, -2, "generation");
        haylen::lua::Stack::push(L, value.receivedBytes);
        lua_setfield(L, -2, "receivedBytes");
        haylen::lua::Stack::push(L, value.totalBytes);
        lua_setfield(L, -2, "totalBytes");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::content
