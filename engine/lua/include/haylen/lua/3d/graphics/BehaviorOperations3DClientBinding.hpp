// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3f5a8b42c991fac5410d76c0502870db471d22148e876d9a5aa87b9b9631bf5e`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/3d/graphics/BehaviorOperation3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperations3DClient.hpp"
#include "haylen/lua/3d/graphics/ScriptedBehaviorOperation3DProvider.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The client of the service `haylen.graphics3d.BehaviorOperations3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The operations that the nodes of the behavior graphs of models run for the glTF extensions that plugins implement, beside those of `KHR_interactivity`, `KHR_node_selectability` and `KHR_node_hoverability` that the engine runs itself.
class BehaviorOperations3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.graphics3d.BehaviorOperations3D";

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
            const haylen::graphics3d::BehaviorOperations3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto extension = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto operation = readGraphics3dBehaviorOperation3DObject(L, 4, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(extension, name, operation, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorOperations3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto operation = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(operation);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::graphics3d::BehaviorOperation3DClient readGraphics3dBehaviorOperation3DObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.graphics3d.BehaviorOperation3D", object)) {
            return haylen::graphics3d::BehaviorOperation3DClient(object);
        }
        if (lua_istable(L, index)) {
            if (const std::string_view missing = haylen::lua::graphics3d::ScriptedBehaviorOperation3DProvider::findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.graphics3d.BehaviorOperation3D", missing);
            }
            auto provider = std::make_unique<haylen::lua::graphics3d::ScriptedBehaviorOperation3DProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::graphics3d::BehaviorOperation3DClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.graphics3d.BehaviorOperation3D");
        return haylen::graphics3d::BehaviorOperation3DClient();
    }
};

} // namespace haylen::lua::graphics3d
