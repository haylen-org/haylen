// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b6be9aac4859775d4b7e470d3c17884a21ab7136af43933e6527cf6fd738d13d`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/StageHookClient.hpp"
#include "haylen/core/StageHooksClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/core/ScriptedStageHookProvider.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.StageHooks` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The hooks that plugins add to the stages of the frame while the app runs, such as the hooks of scripts, which run among the hooks that the definitions of plugins declare, placed by the same `before` and `after`. A hook runs from the next run of its stage on, and a hook that leaves runs no more, also within the run of its stage.
class StageHooksClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.StageHooks";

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
            const haylen::core::StageHooksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stage = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto placement = readCoreStageHooksPlacement(L, 3, storage);
            const auto hook = readCoreStageHookObject(L, 4, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(stage, placement, hook, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::StageHooksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto hook = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(hook);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::core::StageHookClient readCoreStageHookObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.core.StageHook", object)) {
            return haylen::core::StageHookClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::core::ScriptedStageHookProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.core.StageHook", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::core::StageHookClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.core.StageHook");
        return haylen::core::StageHookClient();
    }

    [[nodiscard]] static haylen::core::StageHooksClient::Placement readCoreStageHooksPlacement(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::StageHooksClient::Placement result;
        haylen::lua::ContractValues::readField(L, table, "plugin", [&] { result.plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "before", [&] { result.before = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "after", [&] { result.after = readStringList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::core
