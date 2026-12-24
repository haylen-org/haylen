// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `38e18affe5896f59aa4171bf0c1fffd17840ced5fd5f5daf03f5072d6e1e20fc`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/tweens/ScriptedInterpolatorProvider.hpp"
#include "haylen/tweens/InterpolatorClient.hpp"
#include "haylen/tweens/InterpolatorsClient.hpp"

namespace haylen::lua::tweens {

// The client of the service `haylen.tweens.Interpolators` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The interpolators that plugins add by name, which a tween names in `interpolator` in place of the blend of the kind of its value.
class InterpolatorsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.Interpolators";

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
            const haylen::tweens::InterpolatorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto interpolator = readTweensInterpolatorObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, interpolator, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::InterpolatorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto interpolator = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(interpolator);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::tweens::InterpolatorClient readTweensInterpolatorObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.tweens.Interpolator", object)) {
            return haylen::tweens::InterpolatorClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::tweens::ScriptedInterpolatorProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.tweens.Interpolator", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::tweens::InterpolatorClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.tweens.Interpolator");
        return haylen::tweens::InterpolatorClient();
    }
};

} // namespace haylen::lua::tweens
