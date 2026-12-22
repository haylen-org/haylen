// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e28fb1515648cdfe4d424f4513351aee306b0cce0e5302f93001f7791e34f6b2`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/NativeViewMakerClient.hpp"
#include "haylen/platform/NativeViewMakersProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.NativeViewMakers` that a Lua table gives, calling the method of the table with the name of each function. The makers of the native views of plugins that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which the platforms that show the views of engine parts ask for the view of a `nativeView` node. A view of a plugin holds one maker at a time.
class ScriptedNativeViewMakers final : public haylen::platform::NativeViewMakersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNativeViewMakers() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.NativeViewMakers";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view plugin, std::string_view view, haylen::platform::NativeViewMakerClient maker, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, plugin);
            haylen::lua::Stack::push(L, view);
            haylen::lua::ContractValues::pushObject(L, maker.getObject(), "haylen.platform.NativeViewMaker", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle maker) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, maker);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
