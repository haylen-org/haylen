// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `326bfa16461d11ad695dcdbfd765a436def2f3faa9592dbcd4065c9abcb4a7aa`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/PresentationStyleClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.PresentationStyle` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. How the presentations of a style lay out, look and move, which `haylen.ui.PresentationStyles` keeps by name, such as a panel that slides in from the end edge. The navigation reads the traits of the style once as it presents a screen, and in every frame that the presentation draws asks whether the style becomes another one on that frame, then asks the layout of the style it shows as.
class PresentationStyleClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.PresentationStyle";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"describe", &describe},
            {"adapt", &adapt},
            {"layout", &layout},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int describe(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PresentationStyleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.describe();
            pushUiPresentationStyleTraits(L, result);
            return 1;
        });
        // clang-format on
    }

    static int adapt(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PresentationStyleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto frame = readUiPresentationStyleFrame(L, 2);
            const auto result = client.adapt(frame);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int layout(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PresentationStyleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto frame = readUiPresentationStyleFrame(L, 2);
            const auto result = client.layout(frame);
            pushUiPresentationStyleLayout(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushUiPresentationStyleLayout(lua_State* L, const haylen::ui::PresentationStyleClient::Layout& value) {
        lua_createtable(L, 0, 12);
        haylen::lua::Stack::push(L, value.area);
        lua_setfield(L, -2, "area");
        haylen::lua::Stack::push(L, value.surface);
        lua_setfield(L, -2, "surface");
        haylen::lua::Stack::push(L, value.radii);
        lua_setfield(L, -2, "radii");
        haylen::lua::Stack::push(L, value.grabber);
        lua_setfield(L, -2, "grabber");
        haylen::lua::Stack::push(L, value.arrow);
        lua_setfield(L, -2, "arrow");
        haylen::lua::Stack::push(L, value.arrowTip);
        lua_setfield(L, -2, "arrowTip");
        haylen::lua::Stack::push(L, value.arrowUp);
        lua_setfield(L, -2, "arrowUp");
        haylen::lua::Stack::push(L, value.behindScale);
        lua_setfield(L, -2, "behindScale");
        haylen::lua::Stack::push(L, value.backdrop);
        lua_setfield(L, -2, "backdrop");
        haylen::lua::Stack::push(L, value.shadow);
        lua_setfield(L, -2, "shadow");
        haylen::lua::Stack::push(L, value.background);
        lua_setfield(L, -2, "background");
        haylen::lua::Stack::push(L, value.drag);
        lua_setfield(L, -2, "drag");
    }

    static void pushUiPresentationStyleTraits(lua_State* L, const haylen::ui::PresentationStyleClient::Traits& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.effect);
        lua_setfield(L, -2, "effect");
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
        haylen::lua::Stack::push(L, value.modeless);
        lua_setfield(L, -2, "modeless");
        haylen::lua::Stack::push(L, value.anchored);
        lua_setfield(L, -2, "anchored");
    }

    [[nodiscard]] static haylen::ui::PresentationStyleClient::Frame readUiPresentationStyleFrame(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::PresentationStyleClient::Frame result;
        lua_getfield(L, table, "display");
        if (!lua_isnil(L, -1)) {
            result.display = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "safe");
        if (!lua_isnil(L, -1)) {
            result.safe = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pointsPerUnit");
        if (!lua_isnil(L, -1)) {
            result.pointsPerUnit = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "radius");
        if (!lua_isnil(L, -1)) {
            result.radius = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "contentHeight");
        if (!lua_isnil(L, -1)) {
            result.contentHeight = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "anchored");
        if (!lua_isnil(L, -1)) {
            result.anchored = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "anchor");
        if (!lua_isnil(L, -1)) {
            result.anchor = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "rightToLeft");
        if (!lua_isnil(L, -1)) {
            result.rightToLeft = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "compact");
        if (!lua_isnil(L, -1)) {
            result.compact = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "offset");
        if (!lua_isnil(L, -1)) {
            result.offset = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "top");
        if (!lua_isnil(L, -1)) {
            result.top = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "highest");
        if (!lua_isnil(L, -1)) {
            result.highest = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "lowest");
        if (!lua_isnil(L, -1)) {
            result.lowest = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "modal");
        if (!lua_isnil(L, -1)) {
            result.modal = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxWidth");
        if (!lua_isnil(L, -1)) {
            result.maxWidth = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxHeight");
        if (!lua_isnil(L, -1)) {
            result.maxHeight = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "grabber");
        if (!lua_isnil(L, -1)) {
            result.grabber = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::ui
