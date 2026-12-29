// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6217e17462b5717ee516988561cb2efa7f74b625c2900047026890240db8c086`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"
#include "haylen/storage/SaveSlotsProvider.hpp"

namespace haylen::lua::storage {

// The provider of the service `haylen.storage.SaveSlots` that a Lua table gives, calling the method of the table with the name of each function. The save slots of the app, each one a JSON value with a summary, a save version, an origin, a checksum and a backup, which the scripts of `haylen.storage` read and write too. The calls run with the operations of the storage on the I/O pool and answer through their callbacks on the frame thread.
class ScriptedSaveSlotsProvider final : public haylen::storage::SaveSlotsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSaveSlotsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.SaveSlots";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"write", "read", "remove", "list", "exportSlot", "importSlot"});
    }

    void write(const haylen::storage::SaveSlotsClient::Save& save, HaylenCallback answer) override {
        // clang-format off
        runMethod("write", [&](lua_State* L) {
            pushStorageSaveSlotsSave(L, save);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveSlotsWritten);
            callCompleting(L, "write", 2, kStorageSaveSlotsWrittenFailure);
        });
        // clang-format on
    }

    void read(std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("read", [&](lua_State* L) {
            haylen::lua::Stack::push(L, slot);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveSlotsLoaded);
            callCompleting(L, "read", 3, kStorageSaveSlotsLoadedFailure);
        });
        // clang-format on
    }

    void remove(std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, slot);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveSlotsRemoved);
            callCompleting(L, "remove", 3, kStorageSaveSlotsRemovedFailure);
        });
        // clang-format on
    }

    void list(HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("list", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveSlotsListing);
            callCompleting(L, "list", 2, kStorageSaveSlotsListingFailure);
        });
        // clang-format on
    }

    void exportSlot(std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("exportSlot", [&](lua_State* L) {
            haylen::lua::Stack::push(L, slot);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveSlotsExported);
            callCompleting(L, "exportSlot", 3, kStorageSaveSlotsExportedFailure);
        });
        // clang-format on
    }

    void importSlot(std::string_view slot, std::span<const std::byte> bytes, haylen::storage::SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("importSlot", [&](lua_State* L) {
            haylen::lua::Stack::push(L, slot);
            haylen::lua::ContractValues::pushBytes(L, bytes);
            haylen::lua::Stack::push(L, policy);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveSlotsImported);
            callCompleting(L, "importSlot", 5, kStorageSaveSlotsImportedFailure);
        });
        // clang-format on
    }

  private:
    static constexpr FailedAnswer kStorageSaveSlotsExportedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageSaveSlotsImportedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageSaveSlotsListingFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageSaveSlotsLoadedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageSaveSlotsRemovedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageSaveSlotsWrittenFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static void callStorageSaveSlotsExported(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveSlotsClient::Exported value = readStorageSaveSlotsExported(L, index, storage);
        const HaylenStorageSaveSlotsExported converted = haylen::storage::SaveSlotsClient::Exported::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageSaveSlotsImported(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveSlotsClient::Imported value = readStorageSaveSlotsImported(L, index, storage);
        const HaylenStorageSaveSlotsImported converted = haylen::storage::SaveSlotsClient::Imported::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageSaveSlotsListing(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveSlotsClient::Listing value = readStorageSaveSlotsListing(L, index, storage);
        const HaylenStorageSaveSlotsListing converted = haylen::storage::SaveSlotsClient::Listing::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageSaveSlotsLoaded(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveSlotsClient::Loaded value = readStorageSaveSlotsLoaded(L, index, storage);
        const HaylenStorageSaveSlotsLoaded converted = haylen::storage::SaveSlotsClient::Loaded::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageSaveSlotsRemoved(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveSlotsClient::Removed value = readStorageSaveSlotsRemoved(L, index, storage);
        const HaylenStorageSaveSlotsRemoved converted = haylen::storage::SaveSlotsClient::Removed::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageSaveSlotsWritten(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveSlotsClient::Written value = readStorageSaveSlotsWritten(L, index, storage);
        const HaylenStorageSaveSlotsWritten converted = haylen::storage::SaveSlotsClient::Written::toC(value);
        callback.invoke(converted.header);
    }

    static void pushStorageSaveSlotsSave(lua_State* L, const haylen::storage::SaveSlotsClient::Save& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.slot);
        lua_setfield(L, -2, "slot");
        haylen::lua::Stack::push(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.summary);
        lua_setfield(L, -2, "summary");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    [[nodiscard]] static haylen::storage::SaveSlotsClient::Exported readStorageSaveSlotsExported(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveSlotsClient::Exported result;
        haylen::lua::ContractValues::readField(L, table, "found", [&] { result.found = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bytes", [&] { result.bytes = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::SaveSlotsClient::Imported readStorageSaveSlotsImported(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveSlotsClient::Imported result;
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::storage::SaveSlotsClient::SyncState>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::SaveSlotsClient::Info readStorageSaveSlotsInfo(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveSlotsClient::Info result;
        haylen::lua::ContractValues::readField(L, table, "slot", [&] { result.slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "savedAt", [&] { result.savedAt = haylen::lua::Stack::read<std::int64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "summary", [&] { result.summary = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "version", [&] { result.version = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "recovered", [&] { result.recovered = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "damaged", [&] { result.damaged = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenStorageSaveSlotsInfo> readStorageSaveSlotsInfoList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenStorageSaveSlotsInfo> items = storage.makeItems<HaylenStorageSaveSlotsInfo>(count);
        const std::span<haylen::storage::SaveSlotsClient::Info> values = storage.makeItems<haylen::storage::SaveSlotsClient::Info>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readStorageSaveSlotsInfo(L, -1, storage); });
            items[position] = haylen::storage::SaveSlotsClient::Info::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::storage::SaveSlotsClient::Listing readStorageSaveSlotsListing(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveSlotsClient::Listing result;
        haylen::lua::ContractValues::readField(L, table, "slots", [&] { result.slots = readStorageSaveSlotsInfoList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::SaveSlotsClient::Loaded readStorageSaveSlotsLoaded(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveSlotsClient::Loaded result;
        haylen::lua::ContractValues::readField(L, table, "found", [&] { result.found = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::SaveSlotsClient::Removed readStorageSaveSlotsRemoved(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveSlotsClient::Removed result;
        haylen::lua::ContractValues::readField(L, table, "removed", [&] { result.removed = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::SaveSlotsClient::Written readStorageSaveSlotsWritten(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveSlotsClient::Written result;
        haylen::lua::ContractValues::readField(L, table, "info", [&] { result.info = readStorageSaveSlotsInfo(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }
};

} // namespace haylen::lua::storage
