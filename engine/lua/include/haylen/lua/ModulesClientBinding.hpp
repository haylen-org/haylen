// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `026593c7a9fb9a00b52db1d6f689db4a48323a0c29cfb7e2dba336c87feb8447`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModulesClient.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedModule.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The client of the service `haylen.lua.Modules` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The Lua modules that scripts require by name besides the modules of the engine, such as `maps` of a plugin: a module of Lua source runs the first time a script requires it, and a module of objects is a table of named objects of registered types, whose properties and methods scripts reach with no binding of their own.
class ModulesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.lua.Modules";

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
            const haylen::lua::ModulesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto module = readLuaModuleObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, module, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::lua::ModulesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto module = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(module);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::lua::ModuleClient readLuaModuleObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.lua.Module", object)) {
            return haylen::lua::ModuleClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ScriptedModule>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::lua::ModuleClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.lua.Module", true);
        return haylen::lua::ModuleClient();
    }
};

} // namespace haylen::lua
