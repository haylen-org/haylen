// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5e212c43f92f65648e2f8adbe1eac0c2e6a6565a1d2b7aa3c72badf173c933f2`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/ServiceProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The provider of the interface `haylen.lua.Service` that a Lua table gives, calling the method of the table with the name of each function. A service that a plugin publishes for scripts.
class ScriptedServiceProvider final : public haylen::lua::ServiceProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedServiceProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.lua.Service";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getInstance"});
    }

    [[nodiscard]] HaylenInstance getInstance() noexcept override {
        HaylenInstance result{};
        try {
            // clang-format off
            runMethod("getInstance", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::ContractValues::readInstance(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }
};

} // namespace haylen::lua
