// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `726cef5b70919e7a32a50447bbdf919dab82ad30e1656ce05543cd4f16e7366a`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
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

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::storage
