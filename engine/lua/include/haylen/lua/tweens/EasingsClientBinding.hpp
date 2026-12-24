// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cd004beee51b9046c2f5ca229b094142fb66ca4b7e8b78ef83b7dab5c3af0a69`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/tweens/ScriptedEasingProvider.hpp"
#include "haylen/tweens/EasingClient.hpp"
#include "haylen/tweens/EasingsClient.hpp"

namespace haylen::lua::tweens {

// The client of the service `haylen.tweens.Easings` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The easing curves that plugins add by name, which tweens and the transitions of scenes take next to the standard curves.
class EasingsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.Easings";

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
            const haylen::tweens::EasingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto easing = readTweensEasingObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, easing, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::EasingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto easing = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(easing);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::tweens::EasingClient readTweensEasingObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.tweens.Easing", object)) {
            return haylen::tweens::EasingClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::tweens::ScriptedEasingProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.tweens.Easing", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::tweens::EasingClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.tweens.Easing");
        return haylen::tweens::EasingClient();
    }
};

} // namespace haylen::lua::tweens
