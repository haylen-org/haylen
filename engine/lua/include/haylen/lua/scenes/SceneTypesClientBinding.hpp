// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c49a24e67c3ced71b0cc0ad04f35887466df16c0d3fccc93dc83db49e6334f08`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/scenes/ScriptedSceneTypeProvider.hpp"
#include "haylen/scenes/SceneTypeClient.hpp"
#include "haylen/scenes/SceneTypesClient.hpp"

namespace haylen::lua::scenes {

// The client of the service `haylen.scenes.SceneTypes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The types of scenes that plugins add by name, which `Scenes.push` and `Scenes.replace` make scenes of.
class SceneTypesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.scenes.SceneTypes";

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
            const haylen::scenes::SceneTypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto type = readScenesSceneTypeObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, type, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto type = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(type);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::scenes::SceneTypeClient readScenesSceneTypeObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.scenes.SceneType", object)) {
            return haylen::scenes::SceneTypeClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::scenes::ScriptedSceneTypeProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.scenes.SceneType", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::scenes::SceneTypeClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.scenes.SceneType");
        return haylen::scenes::SceneTypeClient();
    }
};

} // namespace haylen::lua::scenes
