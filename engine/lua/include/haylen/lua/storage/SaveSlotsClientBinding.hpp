// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c599d8fc61b8d3b5a58cca9a6dad25e38ed0abfe2b2c5c9e53c49be3e1844727`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.SaveSlots` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The save slots of the app, each one a JSON value with a summary, a save version, a revision, a checksum and a backup, which the scripts of `haylen.storage` read and write too. The calls run with the operations of the storage on the I/O pool and answer through their callbacks on the frame thread.
class SaveSlotsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.SaveSlots";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"write", &write},
            {"read", &read},
            {"remove", &remove},
            {"list", &list},
            {"exportSlot", &exportSlot},
            {"importSlot", &importSlot},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int write(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveSlotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto save = readStorageSaveSlotsSave(L, 2, storage);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 3, &pushCStorageSaveSlotsWritten, storage);
            storage.handCallbacks();
            client.write(save, answer);
            return 0;
        });
        // clang-format on
    }

    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveSlotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 4, &pushCStorageSaveSlotsLoaded, storage);
            storage.handCallbacks();
            client.read(slot, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveSlotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 4, &pushCStorageSaveSlotsRemoved, storage);
            storage.handCallbacks();
            client.remove(slot, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int list(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveSlotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 3, &pushCStorageSaveSlotsListing, storage);
            storage.handCallbacks();
            client.list(owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int exportSlot(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveSlotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 4, &pushCStorageSaveSlotsExported, storage);
            storage.handCallbacks();
            client.exportSlot(slot, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static int importSlot(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveSlotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto bytes = haylen::lua::ContractValues::readBytes(L, 3, storage);
            const auto policy = haylen::lua::Stack::read<haylen::storage::SaveSlotsClient::ImportPolicy>(L, 4);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 6, &pushCStorageSaveSlotsImported, storage);
            storage.handCallbacks();
            client.importSlot(slot, bytes, policy, owner, answer);
            return 0;
        });
        // clang-format on
    }

    static void pushCStorageSaveSlotsExported(lua_State* L, const void* value) {
        pushStorageSaveSlotsExported(L, haylen::storage::SaveSlotsClient::Exported::fromC(*static_cast<const HaylenStorageSaveSlotsExported*>(value)));
    }

    static void pushCStorageSaveSlotsImported(lua_State* L, const void* value) {
        pushStorageSaveSlotsImported(L, haylen::storage::SaveSlotsClient::Imported::fromC(*static_cast<const HaylenStorageSaveSlotsImported*>(value)));
    }

    static void pushCStorageSaveSlotsListing(lua_State* L, const void* value) {
        pushStorageSaveSlotsListing(L, haylen::storage::SaveSlotsClient::Listing::fromC(*static_cast<const HaylenStorageSaveSlotsListing*>(value)));
    }

    static void pushCStorageSaveSlotsLoaded(lua_State* L, const void* value) {
        pushStorageSaveSlotsLoaded(L, haylen::storage::SaveSlotsClient::Loaded::fromC(*static_cast<const HaylenStorageSaveSlotsLoaded*>(value)));
    }

    static void pushCStorageSaveSlotsRemoved(lua_State* L, const void* value) {
        pushStorageSaveSlotsRemoved(L, haylen::storage::SaveSlotsClient::Removed::fromC(*static_cast<const HaylenStorageSaveSlotsRemoved*>(value)));
    }

    static void pushCStorageSaveSlotsWritten(lua_State* L, const void* value) {
        pushStorageSaveSlotsWritten(L, haylen::storage::SaveSlotsClient::Written::fromC(*static_cast<const HaylenStorageSaveSlotsWritten*>(value)));
    }

    static void pushStorageSaveSlotsExported(lua_State* L, const haylen::storage::SaveSlotsClient::Exported& value) {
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

    static void pushStorageSaveSlotsImported(lua_State* L, const haylen::storage::SaveSlotsClient::Imported& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.replaced);
        lua_setfield(L, -2, "replaced");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStorageSaveSlotsInfo(lua_State* L, const haylen::storage::SaveSlotsClient::Info& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.slot);
        lua_setfield(L, -2, "slot");
        haylen::lua::Stack::push(L, value.savedAt);
        lua_setfield(L, -2, "savedAt");
        haylen::lua::Stack::push(L, value.summary);
        lua_setfield(L, -2, "summary");
        haylen::lua::Stack::push(L, value.version);
        lua_setfield(L, -2, "version");
        haylen::lua::Stack::push(L, value.revision);
        lua_setfield(L, -2, "revision");
        haylen::lua::Stack::push(L, value.recovered);
        lua_setfield(L, -2, "recovered");
        haylen::lua::Stack::push(L, value.damaged);
        lua_setfield(L, -2, "damaged");
    }

    static void pushStorageSaveSlotsInfoList(lua_State* L, std::span<const HaylenStorageSaveSlotsInfo> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushStorageSaveSlotsInfo(L, haylen::storage::SaveSlotsClient::Info::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushStorageSaveSlotsListing(lua_State* L, const haylen::storage::SaveSlotsClient::Listing& value) {
        lua_createtable(L, 0, 3);
        pushStorageSaveSlotsInfoList(L, value.slots);
        lua_setfield(L, -2, "slots");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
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

    static void pushStorageSaveSlotsRemoved(lua_State* L, const haylen::storage::SaveSlotsClient::Removed& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.removed);
        lua_setfield(L, -2, "removed");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStorageSaveSlotsWritten(lua_State* L, const haylen::storage::SaveSlotsClient::Written& value) {
        lua_createtable(L, 0, 3);
        pushStorageSaveSlotsInfo(L, value.info);
        lua_setfield(L, -2, "info");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    [[nodiscard]] static haylen::storage::SaveSlotsClient::Save readStorageSaveSlotsSave(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveSlotsClient::Save result;
        haylen::lua::ContractValues::readField(L, table, "slot", [&] { result.slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "summary", [&] { result.summary = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::storage
