// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b4cc3dd697b8b51ca42ea18bebc0ec1ea775c299d191d998633f04a6152fc1ba`.
#pragma once

#include <exception>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/CrashReportsProvider.hpp"

namespace haylen::lua::platform {

// The provider of `haylen.platform.CrashReports` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The native crashes of the process, which the runtime of the platform catches into a small JSON report that the next start of the app reads. A report holds the reason of the crash and the context that the frame thread published last, and the crash then goes on to the handler that was there before, so the crash reporters of the system and of plugins still see the real crash.
class ScriptedCrashReports final : public haylen::platform::CrashReportsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCrashReports() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.platform.CrashReports";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void setReport(std::string_view path) override {
        // clang-format off
        runMethod("setReport", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint64_t getContextRoom() noexcept override {
        std::uint64_t result{};
        try {
            // clang-format off
            runMethod("getContextRoom", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setContext(std::string_view json) noexcept override {
        try {
            // clang-format off
            runMethod("setContext", [&](lua_State* L) {
                haylen::lua::Stack::push(L, json);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }
};

} // namespace haylen::lua::platform
