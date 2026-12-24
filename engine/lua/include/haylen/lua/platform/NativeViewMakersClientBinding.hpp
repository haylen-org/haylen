// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7fcbbbe7c466955d7b81dee397bce686591ee05f7a2e0eaff0b3ffa706fe44bf`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/platform/ScriptedNativeViewMakerProvider.hpp"
#include "haylen/platform/NativeViewMakerClient.hpp"
#include "haylen/platform/NativeViewMakersClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.NativeViewMakers` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The makers of the native views of plugins that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which the platforms that show the views of engine parts ask for the view of a `nativeView` node. A view of a plugin holds one maker at a time.
class NativeViewMakersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.NativeViewMakers";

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
            const haylen::platform::NativeViewMakersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto view = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto maker = readPlatformNativeViewMakerObject(L, 4, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(plugin, view, maker, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewMakersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto maker = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(maker);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::NativeViewMakerClient readPlatformNativeViewMakerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.NativeViewMaker", object)) {
            return haylen::platform::NativeViewMakerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedNativeViewMakerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.platform.NativeViewMaker", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::NativeViewMakerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.NativeViewMaker");
        return haylen::platform::NativeViewMakerClient();
    }
};

} // namespace haylen::lua::platform
