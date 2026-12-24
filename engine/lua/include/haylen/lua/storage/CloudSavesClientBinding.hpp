// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `314b432adb2b50482ae282c54dadc162a768af6476be46e81fe2f5c58a84539c`.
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

// The client of the service `haylen.storage.CloudSaves` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Moves the save slots of the app between the device and the backends of `SaveBackends`, such as the cloud saves of a store. A copy takes the place of another one only when it goes on from it, so two devices that both played end in the state `conflict`, which changes nothing until `resolve` gets the choice of the player. Every call answers once through its callback on the frame thread, with the failure of the slot or of the backend. A backend that leaves before it answers fails the call.
class CloudSavesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.CloudSaves";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"push", &push},
            {"pull", &pull},
            {"resolve", &resolve},
            {"readRemote", &readRemote},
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
            const auto answer = haylen::lua::ContractValues::readCallback(L, 5, &pushCStorageCloudSavesSynced, storage);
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
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 5, &pushCStorageCloudSavesSynced, storage);
            storage.handCallbacks();
            client.pull(backend, slot, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int resolve(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::CloudSavesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto backend = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto resolution = readStorageCloudSavesResolution(L, 3, storage);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 4, &pushCStorageCloudSavesSynced, storage);
            storage.handCallbacks();
            client.resolve(backend, resolution, answer);
            return 0;
        });
        // clang-format on
    }

    static int readRemote(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::CloudSavesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto backend = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 5, &pushCStorageSaveSlotsLoaded, storage);
            storage.handCallbacks();
            client.readRemote(backend, slot, owner, answer);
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

    static void pushCStorageCloudSavesSynced(lua_State* L, const void* value) {
        pushStorageCloudSavesSynced(L, haylen::storage::CloudSavesClient::Synced::fromC(*static_cast<const HaylenStorageCloudSavesSynced*>(value)));
    }

    static void pushCStorageSaveBackendDone(lua_State* L, const void* value) {
        pushStorageSaveBackendDone(L, haylen::storage::SaveBackendClient::Done::fromC(*static_cast<const HaylenStorageSaveBackendDone*>(value)));
    }

    static void pushCStorageSaveSlotsLoaded(lua_State* L, const void* value) {
        pushStorageSaveSlotsLoaded(L, haylen::storage::SaveSlotsClient::Loaded::fromC(*static_cast<const HaylenStorageSaveSlotsLoaded*>(value)));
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

    static void pushStorageCloudSavesSynced(lua_State* L, const haylen::storage::CloudSavesClient::Synced& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        pushStorageSaveSlotsInfo(L, value.device);
        lua_setfield(L, -2, "device");
        pushStorageSaveSlotsInfo(L, value.cloud);
        lua_setfield(L, -2, "cloud");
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

    static void pushStorageSaveSlotsInfo(lua_State* L, const haylen::storage::SaveSlotsClient::Info& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.slot);
        lua_setfield(L, -2, "slot");
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.savedAt);
        lua_setfield(L, -2, "savedAt");
        haylen::lua::Stack::push(L, value.summary);
        lua_setfield(L, -2, "summary");
        haylen::lua::Stack::push(L, value.version);
        lua_setfield(L, -2, "version");
        haylen::lua::Stack::push(L, value.recovered);
        lua_setfield(L, -2, "recovered");
        haylen::lua::Stack::push(L, value.damaged);
        lua_setfield(L, -2, "damaged");
    }

    static void pushStorageSaveSlotsLoaded(lua_State* L, const haylen::storage::SaveSlotsClient::Loaded& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.found);
        lua_setfield(L, -2, "found");
        haylen::lua::Stack::push(L, value.data);
        lua_setfield(L, -2, "data");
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

    [[nodiscard]] static haylen::storage::CloudSavesClient::Resolution readStorageCloudSavesResolution(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::CloudSavesClient::Resolution result;
        haylen::lua::ContractValues::readField(L, table, "slot", [&] { result.slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "device", [&] { result.device = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "cloud", [&] { result.cloud = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "choice", [&] { result.choice = haylen::lua::Stack::read<haylen::storage::CloudSavesClient::Choice>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "summary", [&] { result.summary = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::storage
