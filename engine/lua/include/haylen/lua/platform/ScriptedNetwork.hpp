// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `974eabd1ebdacabefd0312d3c039089709db7cb25964de6f9274c49f02b710b6`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/NetworkProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Network` that a Lua table gives, calling the method of the table with the name of each function. What the platform tells of the network of the app: what the project of the app lacks for network access, which the failures of the sockets of the engine tell the person.
class ScriptedNetwork final : public haylen::platform::NetworkProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNetwork() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Network";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string_view getRequirement() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getRequirement", [&](lua_State* L) {
                callMethod(L, 0, 1);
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

} // namespace haylen::lua::platform
