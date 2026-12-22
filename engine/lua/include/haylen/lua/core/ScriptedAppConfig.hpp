// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8c36c9be032484915c28aa8d1f2cba06f9f18cb36d8e9cdf9ef2e3d259071297`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/core/AppConfigProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the service `haylen.core.AppConfig` that a Lua table gives, calling the method of the table with the name of each function. The sections of `haylen.json` that the plugins of the app read, which the `sections` of their `plugin.json` and the sections that their definitions read name, as the engine read them when the app started.
class ScriptedAppConfig final : public haylen::core::AppConfigProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedAppConfig() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.AppConfig";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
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
