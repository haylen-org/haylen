// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7a79860924729b1448444ad32ae4a149db872ae719298147efdbcee48a7bc413`.
#pragma once

#include <exception>
#include <string>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/NetworkProvider.hpp"

namespace haylen::lua::platform {

// The provider of `haylen.platform.Network` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. What the platform tells of the network of the app: what the project of the app lacks for network access, which the failures of the sockets of the engine tell the person.
class ScriptedNetwork final : public haylen::platform::NetworkProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNetwork() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.platform.Network";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string_view getRequirement() noexcept override {
        try {
            // clang-format off
            runMethod("getRequirement", [&](lua_State* L) {
                callMethod(L, 0, 1);
                getRequirementResult = haylen::lua::Stack::read<std::string>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return getRequirementResult;
    }

  private:
    std::string getRequirementResult;
};

} // namespace haylen::lua::platform
