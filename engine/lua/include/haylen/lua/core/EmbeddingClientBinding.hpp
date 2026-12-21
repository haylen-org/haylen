// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bfef4d1e18787b2de3019c6fbaa30c0c8cf08b22425c0efeaa61f0689cd51f15`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Embedding` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The player of the process, which a platform runtime drives: it runs the launch phases, plays the package that the command line names or the bundled one, replaces the running app whenever a package restarts it, launches and returns from other apps, and plays one frame whenever the runtime asks. Every runtime of the engine and of a port calls it, and the events and the state of the platform reach the engine through the services of the platform.
class EmbeddingClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Embedding";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 11> methods{{
            {"launch", &launch},
            {"create", &create},
            {"start", &start},
            {"frame", &frame},
            {"suspend", &suspend},
            {"resume", &resume},
            {"destroy", &destroy},
            {"shutdown", &shutdown},
            {"listen", &listen},
            {"getExitStatus", &getExitStatus},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int launch(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto phase = haylen::lua::Stack::read<haylen::core::EmbeddingClient::Phase>(L, 2);
            const auto result = client.launch(phase);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readCoreEmbeddingOptions(L, 2, storage);
            client.create(options);
            return 0;
        });
        // clang-format on
    }

    static int start(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.start();
            return 0;
        });
        // clang-format on
    }

    static int frame(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto seconds = haylen::lua::Stack::read<double>(L, 2);
            client.frame(seconds);
            return 0;
        });
        // clang-format on
    }

    static int suspend(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.suspend();
            return 0;
        });
        // clang-format on
    }

    static int resume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.resume();
            return 0;
        });
        // clang-format on
    }

    static int destroy(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.destroy();
            return 0;
        });
        // clang-format on
    }

    static int shutdown(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.shutdown();
            return 0;
        });
        // clang-format on
    }

    static int listen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto listener = haylen::lua::ContractValues::readCallback(L, 2, &pushCCoreEmbeddingReport);
            const auto options = readCoreEmbeddingListenOptions(L, 3);
            client.listen(listener, options);
            return 0;
        });
        // clang-format on
    }

    static int getExitStatus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EmbeddingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getExitStatus();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCCoreEmbeddingReport(lua_State* L, const void* value) {
        pushCoreEmbeddingReport(L, haylen::core::EmbeddingClient::Report::fromC(*static_cast<const HaylenCoreEmbeddingReport*>(value)));
    }

    static void pushCoreEmbeddingReport(lua_State* L, const haylen::core::EmbeddingClient::Report& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.failure);
        lua_setfield(L, -2, "failure");
    }

    [[nodiscard]] static haylen::core::EmbeddingClient::ListenOptions readCoreEmbeddingListenOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::EmbeddingClient::ListenOptions result;
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::core::EmbeddingClient::Options readCoreEmbeddingOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::EmbeddingClient::Options result;
        lua_getfield(L, table, "arguments");
        if (!lua_isnil(L, -1)) {
            result.arguments = readStringList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "audioDevice");
        if (!lua_isnil(L, -1)) {
            result.audioDevice = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "keepsWindowAfterFailure");
        if (!lua_isnil(L, -1)) {
            result.keepsWindowAfterFailure = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "overlaysEveryPackage");
        if (!lua_isnil(L, -1)) {
            result.overlaysEveryPackage = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "canHaltFrames");
        if (!lua_isnil(L, -1)) {
            result.canHaltFrames = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)));
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::core
