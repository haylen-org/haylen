// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `44a0845c084cc61b8f0ac029334afb40710a3792d7157fb2e0ae55b23ee39c94`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the interface `haylen.core.SnapshotPart` that a Lua table gives, calling the method of the table with the name of each function. A part of the state of an app that the steps of its simulation change, such as the bodies of a physics world or the state of a game, which a plugin adds to `Snapshots` under a name. The part keeps its own states by the number of their steps, so it holds whatever it needs to come back, such as the objects that a step destroyed.
class ScriptedSnapshotPartProvider final : public haylen::core::SnapshotPartProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSnapshotPartProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.SnapshotPart";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"save", "restore", "discard"});
    }

    [[nodiscard]] std::uint64_t save(std::uint64_t step) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("save", [&](lua_State* L) {
            haylen::lua::Stack::push(L, step);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void restore(std::uint64_t step) override {
        // clang-format off
        runMethod("restore", [&](lua_State* L) {
            haylen::lua::Stack::push(L, step);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void discard(std::uint64_t before) noexcept override {
        try {
            // clang-format off
            runMethod("discard", [&](lua_State* L) {
                haylen::lua::Stack::push(L, before);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }
};

} // namespace haylen::lua::core
