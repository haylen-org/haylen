// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `dea31c7ad0d1adae81174cf6c42e54eb557452b53b6e4abfa868423efea3ff0b`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/AppConfigProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the service `haylen.core.AppConfig` that a Lua table gives, calling the method of the table with the name of each function. The sections of `haylen.json` that the plugins of the app read, which the `sections` of their `plugin.json` and the sections that their definitions read name, as the engine read them when the app started.
class ScriptedAppConfigProvider final : public haylen::core::AppConfigProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedAppConfigProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.AppConfig";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getSection"});
    }

    [[nodiscard]] std::string_view getSection(std::string_view name) noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getSection", [&](lua_State* L) {
                haylen::lua::Stack::push(L, name);
                callMethod(L, 1, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::core
