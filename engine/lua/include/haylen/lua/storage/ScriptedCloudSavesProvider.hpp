// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b302a876c062fe460c80d37b345b55643b3a1098c28990fdb0933c5769022f17`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/CloudSavesClient.hpp"
#include "haylen/storage/CloudSavesProvider.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"

namespace haylen::lua::storage {

// The provider of the service `haylen.storage.CloudSaves` that a Lua table gives, calling the method of the table with the name of each function. Moves the save slots of the app between the device and the backends of `SaveBackends`, such as the cloud saves of a store. A copy takes the place of another one only when it goes on from it, so two devices that both played end in the state `conflict`, which changes nothing until `resolve` gets the choice of the player. Every call answers once through its callback on the frame thread, with the failure of the slot or of the backend. A backend that leaves before it answers fails the call.
class ScriptedCloudSavesProvider final : public haylen::storage::CloudSavesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCloudSavesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.CloudSaves";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"push", "pull", "resolve", "readRemote", "list", "remove"});
    }

    void push(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("push", [&](lua_State* L) {
            haylen::lua::Stack::push(L, backend);
            haylen::lua::Stack::push(L, slot);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageCloudSavesSynced);
            callCompleting(L, "push", 4, kStorageCloudSavesSyncedFailure);
        });
        // clang-format on
    }

    void pull(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("pull", [&](lua_State* L) {
            haylen::lua::Stack::push(L, backend);
            haylen::lua::Stack::push(L, slot);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageCloudSavesSynced);
            callCompleting(L, "pull", 4, kStorageCloudSavesSyncedFailure);
        });
        // clang-format on
    }

    void resolve(std::string_view backend, const haylen::storage::CloudSavesClient::Resolution& resolution, HaylenCallback answer) override {
        // clang-format off
        runMethod("resolve", [&](lua_State* L) {
            haylen::lua::Stack::push(L, backend);
            pushStorageCloudSavesResolution(L, resolution);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageCloudSavesSynced);
            callCompleting(L, "resolve", 3, kStorageCloudSavesSyncedFailure);
        });
        // clang-format on
    }

    void readRemote(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("readRemote", [&](lua_State* L) {
            haylen::lua::Stack::push(L, backend);
            haylen::lua::Stack::push(L, slot);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveSlotsLoaded);
            callCompleting(L, "readRemote", 4, kStorageSaveSlotsLoadedFailure);
        });
        // clang-format on
    }

    void list(std::string_view backend, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("list", [&](lua_State* L) {
            haylen::lua::Stack::push(L, backend);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageCloudSavesListing);
            callCompleting(L, "list", 3, kStorageCloudSavesListingFailure);
        });
        // clang-format on
    }

    void remove(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, backend);
            haylen::lua::Stack::push(L, slot);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveBackendDone);
            callCompleting(L, "remove", 4, kStorageSaveBackendDoneFailure);
        });
        // clang-format on
    }

  private:
    static constexpr FailedAnswer kStorageCloudSavesListingFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageCloudSavesSyncedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageSaveBackendDoneFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageSaveSlotsLoadedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static void callStorageCloudSavesListing(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::CloudSavesClient::Listing value = readStorageCloudSavesListing(L, index, storage);
        const HaylenStorageCloudSavesListing converted = haylen::storage::CloudSavesClient::Listing::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageCloudSavesSynced(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::CloudSavesClient::Synced value = readStorageCloudSavesSynced(L, index, storage);
        const HaylenStorageCloudSavesSynced converted = haylen::storage::CloudSavesClient::Synced::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageSaveBackendDone(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveBackendClient::Done value = readStorageSaveBackendDone(L, index, storage);
        const HaylenStorageSaveBackendDone converted = haylen::storage::SaveBackendClient::Done::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageSaveSlotsLoaded(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveSlotsClient::Loaded value = readStorageSaveSlotsLoaded(L, index, storage);
        const HaylenStorageSaveSlotsLoaded converted = haylen::storage::SaveSlotsClient::Loaded::toC(value);
        callback.invoke(converted.header);
    }

    static void pushStorageCloudSavesResolution(lua_State* L, const haylen::storage::CloudSavesClient::Resolution& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.slot);
        lua_setfield(L, -2, "slot");
        haylen::lua::Stack::push(L, value.device);
        lua_setfield(L, -2, "device");
        haylen::lua::Stack::push(L, value.cloud);
        lua_setfield(L, -2, "cloud");
        haylen::lua::Stack::push(L, value.choice);
        lua_setfield(L, -2, "choice");
        haylen::lua::Stack::push(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.summary);
        lua_setfield(L, -2, "summary");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    [[nodiscard]] static haylen::storage::CloudSavesClient::Listing readStorageCloudSavesListing(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::CloudSavesClient::Listing result;
        haylen::lua::ContractValues::readField(L, table, "slots", [&] { result.slots = readStorageSaveSlotsInfoList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::CloudSavesClient::Synced readStorageCloudSavesSynced(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::CloudSavesClient::Synced result;
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::storage::SaveSlotsClient::SyncState>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "device", [&] { result.device = readStorageSaveSlotsInfo(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "cloud", [&] { result.cloud = readStorageSaveSlotsInfo(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::SaveBackendClient::Done readStorageSaveBackendDone(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveBackendClient::Done result;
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
};

} // namespace haylen::lua::storage
