// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `70eaa65e57c9b2301e1bd4cc28c20f2443b596a38c678105f652d89f8bd8b022`.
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
#include "haylen/storage/FilesClient.hpp"
#include "haylen/storage/FilesProvider.hpp"

namespace haylen::lua::storage {

// The provider of the service `haylen.storage.Files` that a Lua table gives, calling the method of the table with the name of each function. The files that the app keeps for the person, private to the app and written whole, so a crash leaves the old file or the new one. The calls run one at a time on the I/O pool, in the order they were made, and answer through their callbacks on the frame thread. Paths are relative to the storage folder, with forward slashes.
class ScriptedFilesProvider final : public haylen::storage::FilesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedFilesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.Files";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"read", "write", "remove", "list"});
    }

    void read(std::string_view path, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("read", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageFilesContent);
            callCompleting(L, "read", 3, kStorageFilesContentFailure);
        });
        // clang-format on
    }

    void write(std::string_view path, std::span<const std::byte> bytes, const haylen::storage::FilesClient::WriteOptions& options, HaylenCallback answer) override {
        // clang-format off
        runMethod("write", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            haylen::lua::ContractValues::pushBytes(L, bytes);
            pushStorageFilesWriteOptions(L, options);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageFilesWritten);
            callCompleting(L, "write", 4, kStorageFilesWrittenFailure);
        });
        // clang-format on
    }

    void remove(std::string_view path, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageFilesRemoved);
            callCompleting(L, "remove", 3, kStorageFilesRemovedFailure);
        });
        // clang-format on
    }

    void list(std::string_view folder, HaylenOwner owner, HaylenCallback answer) override {
        // clang-format off
        runMethod("list", [&](lua_State* L) {
            haylen::lua::Stack::push(L, folder);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, answer, &callStorageFilesListing);
            callCompleting(L, "list", 3, kStorageFilesListingFailure);
        });
        // clang-format on
    }

  private:
    static constexpr FailedAnswer kStorageFilesContentFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageFilesListingFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageFilesRemovedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kStorageFilesWrittenFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static void callStorageFilesContent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::FilesClient::Content value = readStorageFilesContent(L, index, storage);
        const HaylenStorageFilesContent converted = haylen::storage::FilesClient::Content::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageFilesListing(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::FilesClient::Listing value = readStorageFilesListing(L, index, storage);
        const HaylenStorageFilesListing converted = haylen::storage::FilesClient::Listing::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageFilesRemoved(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::FilesClient::Removed value = readStorageFilesRemoved(L, index, storage);
        const HaylenStorageFilesRemoved converted = haylen::storage::FilesClient::Removed::toC(value);
        callback.invoke(converted.header);
    }

    static void callStorageFilesWritten(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::storage::FilesClient::Written value = readStorageFilesWritten(L, index, storage);
        const HaylenStorageFilesWritten converted = haylen::storage::FilesClient::Written::toC(value);
        callback.invoke(converted.header);
    }

    static void pushStorageFilesWriteOptions(lua_State* L, const haylen::storage::FilesClient::WriteOptions& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.durable);
        lua_setfield(L, -2, "durable");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    [[nodiscard]] static haylen::storage::FilesClient::Content readStorageFilesContent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::FilesClient::Content result;
        haylen::lua::ContractValues::readField(L, table, "found", [&] { result.found = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bytes", [&] { result.bytes = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::FilesClient::Listing readStorageFilesListing(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::FilesClient::Listing result;
        haylen::lua::ContractValues::readField(L, table, "paths", [&] { result.paths = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::FilesClient::Removed readStorageFilesRemoved(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::FilesClient::Removed result;
        haylen::lua::ContractValues::readField(L, table, "removed", [&] { result.removed = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::storage::FilesClient::Written readStorageFilesWritten(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::FilesClient::Written result;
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
