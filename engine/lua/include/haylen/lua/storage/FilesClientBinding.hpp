// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b127a02e95129257e6c93c592b0f2d05aa893073293f820a16a4af3c873b87a5`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/FilesClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.Files` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The files that the app keeps for the person, private to the app and written whole, so a crash leaves the old file or the new one. The calls run one at a time on the I/O pool, in the order they were made, and answer through their callbacks on the frame thread. Paths are relative to the storage folder, with forward slashes.
class FilesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.Files";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"read", &read},
            {"write", &write},
            {"remove", &remove},
            {"list", &list},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::FilesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 4, &pushCStorageFilesContent, storage);
            storage.handCallbacks();
            client.read(path, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int write(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::FilesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto bytes = haylen::lua::ContractValues::readBytes(L, 3, storage);
            const auto options = readStorageFilesWriteOptions(L, 4);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 5, &pushCStorageFilesWritten, storage);
            storage.handCallbacks();
            client.write(path, bytes, options, answer);
            return 0;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::FilesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 4, &pushCStorageFilesRemoved, storage);
            storage.handCallbacks();
            client.remove(path, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int list(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::FilesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto folder = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 4, &pushCStorageFilesListing, storage);
            storage.handCallbacks();
            client.list(folder, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static void pushCStorageFilesContent(lua_State* L, const void* value) {
        pushStorageFilesContent(L, haylen::core::ContractStruct::read<haylen::storage::FilesClient::Content>(value));
    }

    static void pushCStorageFilesListing(lua_State* L, const void* value) {
        pushStorageFilesListing(L, haylen::core::ContractStruct::read<haylen::storage::FilesClient::Listing>(value));
    }

    static void pushCStorageFilesRemoved(lua_State* L, const void* value) {
        pushStorageFilesRemoved(L, haylen::core::ContractStruct::read<haylen::storage::FilesClient::Removed>(value));
    }

    static void pushCStorageFilesWritten(lua_State* L, const void* value) {
        pushStorageFilesWritten(L, haylen::core::ContractStruct::read<haylen::storage::FilesClient::Written>(value));
    }

    static void pushStorageFilesContent(lua_State* L, const haylen::storage::FilesClient::Content& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.found);
        lua_setfield(L, -2, "found");
        haylen::lua::ContractValues::pushBytes(L, value.bytes);
        lua_setfield(L, -2, "bytes");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStorageFilesListing(lua_State* L, const haylen::storage::FilesClient::Listing& value) {
        lua_createtable(L, 0, 3);
        pushStringList(L, value.paths);
        lua_setfield(L, -2, "paths");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStorageFilesRemoved(lua_State* L, const haylen::storage::FilesClient::Removed& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.removed);
        lua_setfield(L, -2, "removed");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStorageFilesWritten(lua_State* L, const haylen::storage::FilesClient::Written& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::storage::FilesClient::WriteOptions readStorageFilesWriteOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::FilesClient::WriteOptions result;
        haylen::lua::ContractValues::readField(L, table, "durable", [&] { result.durable = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::storage
