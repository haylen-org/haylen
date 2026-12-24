// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `54d8f3cc4b09de7e34d9d046f2c51487735186cca89533e13c307b9bbff0b4c2`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/core/BackgroundTaskClient.hpp"
#include "haylen/core/BackgroundTasksClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/core/ScriptedBackgroundTaskProvider.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.BackgroundTasks` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The tasks that the system runs the app for in the background, such as a refresh that `BGTaskScheduler` of Apple platforms or WorkManager of Android scheduled. The plugin that scheduled a task adds it once the system wakes the app for it. Each task holds the engine for the reason `backgroundTask` until it ends, so an engine starts without a window for it when none runs and runs `source/background.lua` where the app has it, and the app hears `backgroundTaskStarted` and `backgroundTaskEnded`. A task ends when the app finishes it, when its seconds pass, which ends it as a failure before the system stops the app, when its plugin removes it because the system took its time back, or when its owner ends.
class BackgroundTasksClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.BackgroundTasks";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::BackgroundTasksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto task = readCoreBackgroundTaskObject(L, 2, storage);
            const auto description = readCoreBackgroundTasksDescription(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(task, description, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::BackgroundTasksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto task = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(task);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::core::BackgroundTaskClient readCoreBackgroundTaskObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.core.BackgroundTask", object)) {
            return haylen::core::BackgroundTaskClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::core::ScriptedBackgroundTaskProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.core.BackgroundTask", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::core::BackgroundTaskClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.core.BackgroundTask");
        return haylen::core::BackgroundTaskClient();
    }

    [[nodiscard]] static haylen::core::BackgroundTasksClient::Description readCoreBackgroundTasksDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::BackgroundTasksClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "seconds", [&] { result.seconds = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::core
