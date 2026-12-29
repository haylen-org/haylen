// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `06b64772df2f1b4ea396eff31cccb55793e3eca8544cea7f49b56479b0542c0e`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/content/DownloadsClient.hpp"
#include "haylen/content/DownloadsProvider.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::content {

// The provider of the service `haylen.content.Downloads` that a Lua table gives, calling the method of the table with the name of each function. The content that the app downloads: whether an asset is on the device, the assets to bring before a level needs them, and the updates of the content, such as for a screen of a plugin that shows the downloads.
class ScriptedDownloadsProvider final : public haylen::content::DownloadsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedDownloadsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.content.Downloads";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getState", "isLocal", "isGroupLocal", "prefetch", "check", "download", "apply", "cancel"});
    }

    [[nodiscard]] haylen::content::DownloadsClient::State getState() override {
        results.clear();
        haylen::content::DownloadsClient::State result{};
        // clang-format off
        runMethod("getState", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readContentDownloadsState(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool isLocal(std::string_view path) override {
        bool result{};
        // clang-format off
        runMethod("isLocal", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool isGroupLocal(std::string_view group) override {
        bool result{};
        // clang-format off
        runMethod("isGroupLocal", [&](lua_State* L) {
            haylen::lua::Stack::push(L, group);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void prefetch(std::span<const HaylenString> paths, HaylenOwner owner, HaylenCallback finished) override {
        // clang-format off
        runMethod("prefetch", [&](lua_State* L) {
            pushStringList(L, paths);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, finished, &callContentDownloadsFinished);
            callCompleting(L, "prefetch", 3, kContentDownloadsFinishedFailure);
        });
        // clang-format on
    }

    void check(HaylenOwner owner, HaylenCallback checked) override {
        // clang-format off
        runMethod("check", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, checked, &callContentDownloadsChecked);
            callCompleting(L, "check", 2, kContentDownloadsCheckedFailure);
        });
        // clang-format on
    }

    void download(HaylenOwner owner, HaylenCallback finished) override {
        // clang-format off
        runMethod("download", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, finished, &callContentDownloadsFinished);
            callCompleting(L, "download", 2, kContentDownloadsFinishedFailure);
        });
        // clang-format on
    }

    void apply() override {
        // clang-format off
        runMethod("apply", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void cancel() noexcept override {
        try {
            // clang-format off
            runMethod("cancel", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    static constexpr FailedAnswer kContentDownloadsCheckedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static constexpr FailedAnswer kContentDownloadsFinishedFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static void callContentDownloadsChecked(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::content::DownloadsClient::Checked value = readContentDownloadsChecked(L, index, storage);
        const HaylenContentDownloadsChecked converted = haylen::content::DownloadsClient::Checked::toC(value);
        callback.invoke(converted.header);
    }

    static void callContentDownloadsFinished(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::content::DownloadsClient::Finished value = readContentDownloadsFinished(L, index, storage);
        const HaylenContentDownloadsFinished converted = haylen::content::DownloadsClient::Finished::toC(value);
        callback.invoke(converted.header);
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::content::DownloadsClient::Checked readContentDownloadsChecked(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::content::DownloadsClient::Checked result;
        haylen::lua::ContractValues::readField(L, table, "available", [&] { result.available = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "generation", [&] { result.generation = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "downloadBytes", [&] { result.downloadBytes = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::content::DownloadsClient::Finished readContentDownloadsFinished(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::content::DownloadsClient::Finished result;
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::content::DownloadsClient::State readContentDownloadsState(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::content::DownloadsClient::State result;
        haylen::lua::ContractValues::readField(L, table, "status", [&] { result.status = haylen::lua::Stack::read<haylen::content::DownloadsClient::Status>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "generation", [&] { result.generation = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "receivedBytes", [&] { result.receivedBytes = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "totalBytes", [&] { result.totalBytes = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::content
