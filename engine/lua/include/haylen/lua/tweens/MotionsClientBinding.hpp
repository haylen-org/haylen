// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7a7ac1c351a19fef70ab108d1416dad6d55e971773c75fdf10d08c4d0e738fb5`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/tweens/ScriptedMotionFactoryProvider.hpp"
#include "haylen/tweens/MotionFactoryClient.hpp"
#include "haylen/tweens/MotionsClient.hpp"

namespace haylen::lua::tweens {

// The client of the service `haylen.tweens.Motions` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The motions that plugins add by name, which a tween names in `motion` with its parameters, next to the motions of the engine, such as jumps, paths and shakes.
class MotionsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.Motions";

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
            const haylen::tweens::MotionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto factory = readTweensMotionFactoryObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, factory, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::MotionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto factory = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(factory);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::tweens::MotionFactoryClient readTweensMotionFactoryObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.tweens.MotionFactory", object)) {
            return haylen::tweens::MotionFactoryClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::tweens::ScriptedMotionFactoryProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.tweens.MotionFactory", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::tweens::MotionFactoryClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.tweens.MotionFactory");
        return haylen::tweens::MotionFactoryClient();
    }
};

} // namespace haylen::lua::tweens
