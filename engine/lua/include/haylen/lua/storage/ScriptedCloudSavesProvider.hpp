// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cbd972fe24f8fbcd9c54793ff0c74cf2e63f2c3a599d3fc4d14bd65d18089c42`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/CloudSavesClient.hpp"
#include "haylen/storage/CloudSavesProvider.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"

namespace haylen::lua::storage {

// The provider of the service `haylen.storage.CloudSaves` that a Lua table gives, calling the method of the table with the name of each function. Moves the save slots of the app between the device and the backends of `SaveBackends`, such as the cloud saves of a store. Every call answers once through its callback on the frame thread, with the failure of the slot or of the backend. A backend that leaves before it answers fails the call.
class ScriptedCloudSavesProvider final : public haylen::storage::CloudSavesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCloudSavesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.CloudSaves";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"push", "pull", "list", "remove"});
    }

    void push(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("push", [&](lua_State* L) {
            haylen::lua::Stack::push(L, backend);
            haylen::lua::Stack::push(L, slot);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveBackendDone);
            callCompleting(L, "push", 4, kStorageSaveBackendDoneFailure);
        });
        // clang-format on
    }

    void pull(std::string_view backend, std::string_view slot, haylen::storage::SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("pull", [&](lua_State* L) {
            haylen::lua::Stack::push(L, backend);
            haylen::lua::Stack::push(L, slot);
            haylen::lua::Stack::push(L, policy);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageSaveSlotsImported);
            callCompleting(L, "pull", 5, kStorageSaveSlotsImportedFailure);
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

    static constexpr FailedAnswer kStorageSaveBackendDoneFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageSaveSlotsImportedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static void callStorageCloudSavesListing(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::CloudSavesClient::Listing value = readStorageCloudSavesListing(L, index, storage);
        const HaylenStorageCloudSavesListing converted = haylen::storage::CloudSavesClient::Listing::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageSaveBackendDone(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveBackendClient::Done value = readStorageSaveBackendDone(L, index, storage);
        const HaylenStorageSaveBackendDone converted = haylen::storage::SaveBackendClient::Done::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageSaveSlotsImported(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::SaveSlotsClient::Imported value = readStorageSaveSlotsImported(L, index, storage);
        const HaylenStorageSaveSlotsImported converted = haylen::storage::SaveSlotsClient::Imported::toC(value);
        callback.invoke(converted.header);
    }

    [[nodiscard]] static haylen::storage::CloudSavesClient::Listing readStorageCloudSavesListing(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::CloudSavesClient::Listing result;
        haylen::lua::ContractValues::readField(L, table, "slots", [&] { result.slots = readStringList(L, -1, storage); });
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

    [[nodiscard]] static haylen::storage::SaveSlotsClient::Imported readStorageSaveSlotsImported(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::SaveSlotsClient::Imported result;
        haylen::lua::ContractValues::readField(L, table, "replaced", [&] { result.replaced = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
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

} // namespace haylen::lua::storage
