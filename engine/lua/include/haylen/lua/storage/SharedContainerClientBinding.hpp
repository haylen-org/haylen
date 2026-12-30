// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `395eec95cfa30eeab955fecdd2938030b9306b10003cc4c8b348088e429eb693`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/storage/SharedContainerClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.SharedContainer` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The folders of the app groups, which the apps of one developer and their extensions, such as a widget, share, so each reads what the others wrote. The runtime of every platform provides it: the container of the application group on Apple platforms, a folder of the app that its own extensions and services share on Android, a folder of each group under the data folder of the user on Windows and Linux, which every app of the user that names the group shares, and a database of each group in the origin of the page on the web, which the apps of one site share.
class SharedContainerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.SharedContainer";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"getFolder", &getFolder},
            {"getAccess", &getAccess},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getFolder(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SharedContainerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto group = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getFolder(group);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getAccess(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SharedContainerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto group = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getAccess(group);
            pushPlatformAnswer(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushPlatformAnswer(lua_State* L, const haylen::platform::Answer& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        pushPlatformAnswerRequirementList(L, value.missing);
        lua_setfield(L, -2, "missing");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushPlatformAnswerRequirement(lua_State* L, const haylen::platform::AnswerRequirement& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.file);
        lua_setfield(L, -2, "file");
        haylen::lua::Stack::push(L, value.snippet);
        lua_setfield(L, -2, "snippet");
    }

    static void pushPlatformAnswerRequirementList(lua_State* L, std::span<const HaylenPlatformAnswerRequirement> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformAnswerRequirement(L, haylen::platform::AnswerRequirement::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::storage
