// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `27cd08e31958ecf627bd8e5a5a3101c867d8559a7069afaec803945f7569242b`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/AnswerState.hpp"
#include "haylen/storage/SharedContainerProvider.hpp"

namespace haylen::lua::storage {

// The provider of the service `haylen.storage.SharedContainer` that a Lua table gives, calling the method of the table with the name of each function. The folders of the app groups, which the apps of one developer and their extensions, such as a widget, share, so each reads what the others wrote. The runtime of every platform provides it: the container of the application group on Apple platforms, a folder of the app that its own extensions and services share on Android, a folder of each group under the data folder of the user on Windows and Linux, which every app of the user that names the group shares, and a database of each group in the origin of the page on the web, which the apps of one site share.
class ScriptedSharedContainerProvider final : public haylen::storage::SharedContainerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSharedContainerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.SharedContainer";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getFolder"});
    }

    [[nodiscard]] std::string_view getFolder(std::string_view group) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getFolder", [&](lua_State* L) {
            haylen::lua::Stack::push(L, group);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::platform::Answer getAccess(std::string_view group) override {
        results.clear();
        haylen::platform::Answer result{};
        // clang-format off
        const bool given = tryMethod("getAccess", [&](lua_State* L) {
            haylen::lua::Stack::push(L, group);
            callMethod(L, 1, 1);
            result = readPlatformAnswer(L, -1, results);
        });
        // clang-format on
        if (!given) {
            return haylen::storage::SharedContainerProvider::getAccess(group);
        }
        return result;
    }

  private:
    [[nodiscard]] static haylen::platform::Answer readPlatformAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::Answer result;
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::platform::AnswerState>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "missing", [&] { result.missing = readPlatformAnswerRequirementList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::platform::AnswerRequirement readPlatformAnswerRequirement(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AnswerRequirement result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "file", [&] { result.file = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "snippet", [&] { result.snippet = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformAnswerRequirement> readPlatformAnswerRequirementList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformAnswerRequirement> items = storage.makeItems<HaylenPlatformAnswerRequirement>(count);
        const std::span<haylen::platform::AnswerRequirement> values = storage.makeItems<haylen::platform::AnswerRequirement>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readPlatformAnswerRequirement(L, -1, storage); });
            items[position] = haylen::platform::AnswerRequirement::toC(values[position]);
        }
        return items;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::storage
