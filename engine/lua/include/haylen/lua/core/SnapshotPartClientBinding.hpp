// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `07c09ed9e448ac48f11270dce1839d42c0780b7e14f69e815c49d83320cb70c5`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the interface `haylen.core.SnapshotPart` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A part of the state of an app that the steps of its simulation change, such as the bodies of a physics world or the state of a game, which a plugin adds to `Snapshots` under a name. The part keeps its own states by the number of their steps, so it holds whatever it needs to come back, such as the objects that a step destroyed.
class SnapshotPartClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.SnapshotPart";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"save", &save},
            {"restore", &restore},
            {"discard", &discard},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int save(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotPartClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto step = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto result = client.save(step);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int restore(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotPartClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto step = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.restore(step);
            return 0;
        });
        // clang-format on
    }

    static int discard(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotPartClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto before = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.discard(before);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::core
