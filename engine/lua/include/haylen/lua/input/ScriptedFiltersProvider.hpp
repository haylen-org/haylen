// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a984e98df5bb180a87920f614ed09674154c805a28966b3a362a907948c58e22`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/FilterClient.hpp"
#include "haylen/input/FiltersProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The provider of the service `haylen.input.Filters` that a Lua table gives, calling the method of the table with the name of each function. The filters that plugins add, which hear the input of the player as it arrives, in the order they were added, before the input, the UI and the app read it, such as a plugin that turns the keys of a remote into commands of its own. The edits of native text fields reach their fields, and gamepads and the devices of plugins are read as state, so filters never receive them.
class ScriptedFiltersProvider final : public haylen::input::FiltersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedFiltersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.Filters";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(haylen::input::FilterClient filter, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, filter.getObject(), "haylen.input.Filter", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle filter) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, filter);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::input
