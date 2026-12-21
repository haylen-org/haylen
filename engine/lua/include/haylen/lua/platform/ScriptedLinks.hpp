// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `be6e72300e0ba71526f3261801dd892ac35a30fa1e8b8f43e36d637ad7250a09`.
#pragma once

#include <exception>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/LinksProvider.hpp"

namespace haylen::lua::platform {

// The provider of `haylen.platform.Links` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The links of a platform that starts a new process of the app for every link, as Windows and Linux do, whose new process hands its link to the instance of the app that runs.
class ScriptedLinks final : public haylen::platform::LinksProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLinks() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.platform.Links";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] bool forward(std::string_view identifier, std::string_view url) noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("forward", [&](lua_State* L) {
                haylen::lua::Stack::push(L, identifier);
                haylen::lua::Stack::push(L, url);
                callMethod(L, 2, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void listen(std::string_view identifier) override {
        // clang-format off
        runMethod("listen", [&](lua_State* L) {
            haylen::lua::Stack::push(L, identifier);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
