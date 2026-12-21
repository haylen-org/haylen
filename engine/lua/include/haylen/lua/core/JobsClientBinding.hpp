// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9868c3d07c17f0f489d030444a65e0301890dd6e57b0b073a926d8b30f7aac0b`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/JobsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Jobs` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The job system of the engine, which runs the work of plugins on the task pool and the I/O pool, one job after another on serial queues and after the jobs it names, so a plugin never makes threads of its own for engine work. A job is an asynchronous operation: its completion reaches the frame thread once, and its handle cancels it.
class JobsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Jobs";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"schedule", &schedule},
            {"cancel", &cancel},
            {"createQueue", &createQueue},
            {"destroyQueue", &destroyQueue},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int schedule(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::JobsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto work = haylen::lua::ContractValues::readCallback(L, 2, &pushCCoreJobsRun);
            const auto options = readCoreJobsOptions(L, 3, storage);
            const auto result = client.schedule(work, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::JobsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto job = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.cancel(job);
            return 0;
        });
        // clang-format on
    }

    static int createQueue(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::JobsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto options = readCoreJobsQueueOptions(L, 2);
            const auto result = client.createQueue(options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int destroyQueue(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::JobsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto queue = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.destroyQueue(queue);
            return 0;
        });
        // clang-format on
    }

    static void pushCCoreJobsCompletion(lua_State* L, const void* value) {
        pushCoreJobsCompletion(L, haylen::core::JobsClient::Completion::fromC(*static_cast<const HaylenCoreJobsCompletion*>(value)));
    }

    static void pushCCoreJobsRun(lua_State* L, const void* value) {
        pushCoreJobsRun(L, haylen::core::JobsClient::Run::fromC(*static_cast<const HaylenCoreJobsRun*>(value)));
    }

    static void pushCoreJobsCompletion(lua_State* L, const haylen::core::JobsClient::Completion& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.job);
        lua_setfield(L, -2, "job");
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushCoreJobsRun(lua_State* L, const haylen::core::JobsClient::Run& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.job);
        lua_setfield(L, -2, "job");
    }

    [[nodiscard]] static haylen::core::JobsClient::Options readCoreJobsOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::JobsClient::Options result;
        lua_getfield(L, table, "pool");
        if (!lua_isnil(L, -1)) {
            result.pool = haylen::lua::Stack::read<haylen::core::JobsClient::Pool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "queue");
        if (!lua_isnil(L, -1)) {
            result.queue = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "after");
        if (!lua_isnil(L, -1)) {
            result.after = readHandleList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "completion");
        if (!lua_isnil(L, -1)) {
            result.completion = haylen::lua::ContractValues::readCallback(L, -1, &pushCCoreJobsCompletion);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::core::JobsClient::QueueOptions readCoreJobsQueueOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::JobsClient::QueueOptions result;
        lua_getfield(L, table, "pool");
        if (!lua_isnil(L, -1)) {
            result.pool = haylen::lua::Stack::read<haylen::core::JobsClient::Pool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenHandle> readHandleList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenHandle> items = storage.makeItems<HaylenHandle>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<HaylenHandle>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::core
