// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `39f2db5eb612a7a83267e6eb37132d8e42b00d448fc03a632af1f0e5383c9ef9`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/CloudSavesClient.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.CloudSaves` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Moves the save slots of the app between the device and the backends of `SaveBackends`, such as the cloud saves of a store. Every call answers once through its callback on the frame thread, with the failure of the slot or of the backend. A backend that leaves before it answers fails the call.
class CloudSavesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.CloudSaves";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"push", &push},
            {"pull", &pull},
            {"list", &list},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int push(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::CloudSavesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto backend = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 5, &pushCStorageSaveBackendDone, storage);
            storage.handCallbacks();
            client.push(backend, slot, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int pull(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::CloudSavesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto backend = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto policy = haylen::lua::Stack::read<haylen::storage::SaveSlotsClient::ImportPolicy>(L, 4);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 6, &pushCStorageSaveSlotsImported, storage);
            storage.handCallbacks();
            client.pull(backend, slot, policy, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int list(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::CloudSavesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto backend = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 4, &pushCStorageCloudSavesListing, storage);
            storage.handCallbacks();
            client.list(backend, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::CloudSavesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto backend = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 5, &pushCStorageSaveBackendDone, storage);
            storage.handCallbacks();
            client.remove(backend, slot, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static void pushCStorageCloudSavesListing(lua_State* L, const void* value) {
        pushStorageCloudSavesListing(L, haylen::storage::CloudSavesClient::Listing::fromC(*static_cast<const HaylenStorageCloudSavesListing*>(value)));
    }

    static void pushCStorageSaveBackendDone(lua_State* L, const void* value) {
        pushStorageSaveBackendDone(L, haylen::storage::SaveBackendClient::Done::fromC(*static_cast<const HaylenStorageSaveBackendDone*>(value)));
    }

    static void pushCStorageSaveSlotsImported(lua_State* L, const void* value) {
        pushStorageSaveSlotsImported(L, haylen::storage::SaveSlotsClient::Imported::fromC(*static_cast<const HaylenStorageSaveSlotsImported*>(value)));
    }

    static void pushStorageCloudSavesListing(lua_State* L, const haylen::storage::CloudSavesClient::Listing& value) {
        lua_createtable(L, 0, 3);
        pushStringList(L, value.slots);
        lua_setfield(L, -2, "slots");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStorageSaveBackendDone(lua_State* L, const haylen::storage::SaveBackendClient::Done& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStorageSaveSlotsImported(lua_State* L, const haylen::storage::SaveSlotsClient::Imported& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.replaced);
        lua_setfield(L, -2, "replaced");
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
};

} // namespace haylen::lua::storage
