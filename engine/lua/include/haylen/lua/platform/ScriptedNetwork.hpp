// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3d9c416cc5ca8a6e300297a2cba7ca73ac3645677b8a7a5f51776edce98dbc81`.
#pragma once

#include <exception>
#include <string>
#include <string_view>

#include "haylen/lua/ScriptedService.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/NetworkProvider.hpp"

namespace haylen::lua::platform {

// The provider of `haylen.platform.Network` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. What the platform tells of the network of the app: what the project of the app lacks for network access, which the failures of the sockets of the engine tell the person.
class ScriptedNetwork final : public haylen::platform::NetworkProvider, public haylen::lua::ScriptedService {
  public:
    ScriptedNetwork() noexcept : ScriptedService(kService) {}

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
