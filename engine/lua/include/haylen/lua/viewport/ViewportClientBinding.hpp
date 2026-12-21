// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2e422b7ceeded52f758dcdfcf9a2a8b7612308676db285d9d7293ada948fc130`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"
#include "haylen/viewport/ViewportClient.hpp"

namespace haylen::lua::viewport {

// The client of the service `haylen.viewport.Viewport` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Maps the design space of the app onto the framebuffer of its window, again at the start of every frame and whenever the scaling, the design size or the safe area changes.
class ViewportClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.viewport.Viewport";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"getMapping", &getMapping},
            {"setScaling", &setScaling},
            {"setDesignSize", &setDesignSize},
            {"toDesign", &toDesign},
            {"toFramebuffer", &toFramebuffer},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getMapping(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::viewport::ViewportClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getMapping();
            pushViewportViewportMapping(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setScaling(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::viewport::ViewportClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scaling = haylen::lua::Stack::read<haylen::viewport::ScalingPolicy>(L, 2);
            client.setScaling(scaling);
            return 0;
        });
        // clang-format on
    }

    static int setDesignSize(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::viewport::ViewportClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto size = haylen::lua::Stack::read<haylen::math::Vec2>(L, 2);
            client.setDesignSize(size);
            return 0;
        });
        // clang-format on
    }

    static int toDesign(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::viewport::ViewportClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto point = haylen::lua::Stack::read<haylen::math::Vec2>(L, 2);
            const auto result = client.toDesign(point);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int toFramebuffer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::viewport::ViewportClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto point = haylen::lua::Stack::read<haylen::math::Vec2>(L, 2);
            const auto result = client.toFramebuffer(point);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushViewportViewportMapping(lua_State* L, const haylen::viewport::ViewportClient::Mapping& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.framebufferSize);
        lua_setfield(L, -2, "framebufferSize");
        haylen::lua::Stack::push(L, value.designSize);
        lua_setfield(L, -2, "designSize");
        haylen::lua::Stack::push(L, value.scaling);
        lua_setfield(L, -2, "scaling");
        haylen::lua::Stack::push(L, value.pixelRect);
        lua_setfield(L, -2, "pixelRect");
        haylen::lua::Stack::push(L, value.visibleRect);
        lua_setfield(L, -2, "visibleRect");
        haylen::lua::Stack::push(L, value.safeRect);
        lua_setfield(L, -2, "safeRect");
    }
};

} // namespace haylen::lua::viewport
