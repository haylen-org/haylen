// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ec3c241b0961737458fd22dfbbd024b5cc0a4962589af7f8428461d5f56167e3`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/storage/ResumeStoreProvider.hpp"

namespace haylen::lua::storage {

// The provider of the service `haylen.storage.ResumeStore` that a Lua table gives, calling the method of the table with the name of each function. The state that brings the app back where it was after the system ended it in the background, as mobile systems do to free memory, in named sections such as `app`, which the scripts keep, and `navigation`, which the navigation of the interface keeps. The built-in store writes each section to the user storage when the app goes to the background and removes it when the app comes back or stops, and keeps it across a restart, so only a launch after the system ended the app, or a restart, finds it. A plugin that provides this service keeps the state elsewhere, such as in the storage of a platform.
class ScriptedResumeStoreProvider final : public haylen::storage::ResumeStoreProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedResumeStoreProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.ResumeStore";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"keep", "getRestored"});
    }

    void keep(std::string_view section, std::string_view value) override {
        // clang-format off
        runMethod("keep", [&](lua_State* L) {
            haylen::lua::Stack::push(L, section);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::storage::ResumeStoreClient::Restored getRestored(std::string_view section) override {
        results.clear();
        haylen::storage::ResumeStoreClient::Restored result{};
        // clang-format off
        runMethod("getRestored", [&](lua_State* L) {
            haylen::lua::Stack::push(L, section);
            callMethod(L, 1, 1);
            result = readStorageResumeStoreRestored(L, -1, results);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::storage::ResumeStoreClient::Restored readStorageResumeStoreRestored(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::storage::ResumeStoreClient::Restored result;
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "age", [&] { result.age = haylen::lua::Stack::read<double>(L, -1); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::storage
