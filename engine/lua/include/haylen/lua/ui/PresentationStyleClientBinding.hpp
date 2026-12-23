// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2ddee26eb748595814b51298a8391e46669eea2f802c293dad25f012d565a23b`.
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
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::PresentationStyleClient::Frame result;
        haylen::lua::ContractValues::readField(L, table, "display", [&] { result.display = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "safe", [&] { result.safe = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pointsPerUnit", [&] { result.pointsPerUnit = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "radius", [&] { result.radius = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "contentHeight", [&] { result.contentHeight = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "anchored", [&] { result.anchored = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "anchor", [&] { result.anchor = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rightToLeft", [&] { result.rightToLeft = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "compact", [&] { result.compact = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "offset", [&] { result.offset = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "top", [&] { result.top = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "highest", [&] { result.highest = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "lowest", [&] { result.lowest = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "modal", [&] { result.modal = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxWidth", [&] { result.maxWidth = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxHeight", [&] { result.maxHeight = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "grabber", [&] { result.grabber = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ui
