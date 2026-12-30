// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b13323ae84e7edd00eb1585536080978d98d22df1456db642683287df5e054e8`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.Painter` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. What a kind of node or a layer of a plugin draws with, in units of the UI, which the UI hands it for the duration of the call that paints. The UI records what it draws and replays it in the place of the node or the layer, inside the clips of the areas that scroll around it.
class PainterClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Painter";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 16> methods{{
            {"fillRect", &fillRect},
            {"strokeRect", &strokeRect},
            {"fillCircle", &fillCircle},
            {"drawLine", &drawLine},
            {"drawText", &drawText},
            {"drawImage", &drawImage},
            {"pushClip", &pushClip},
            {"popClip", &popClip},
            {"drawBox", &drawBox},
            {"getTextColor", &getTextColor},
            {"getStyleColor", &getStyleColor},
            {"getStyleNumber", &getStyleNumber},
            {"drawParagraph", &drawParagraph},
            {"getFont", &getFont},
            {"drawList", &drawList},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int fillRect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 2);
            const auto radius = haylen::lua::Stack::read<float>(L, 3);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 4);
            client.fillRect(bounds, radius, color);
            return 0;
        });
        // clang-format on
    }

    static int strokeRect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 2);
            const auto radius = haylen::lua::Stack::read<float>(L, 3);
            const auto width = haylen::lua::Stack::read<float>(L, 4);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 5);
            client.strokeRect(bounds, radius, width, color);
            return 0;
        });
        // clang-format on
    }

    static int fillCircle(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto center = haylen::lua::Stack::read<haylen::math::Vec2>(L, 2);
            const auto radius = haylen::lua::Stack::read<float>(L, 3);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 4);
            client.fillCircle(center, radius, color);
            return 0;
        });
        // clang-format on
    }

    static int drawLine(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto from = haylen::lua::Stack::read<haylen::math::Vec2>(L, 2);
            const auto to = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto width = haylen::lua::Stack::read<float>(L, 4);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 5);
            client.drawLine(from, to, width, color);
            return 0;
        });
        // clang-format on
    }

    static int drawText(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 2);
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 4);
            client.drawText(bounds, text, color);
            return 0;
        });
        // clang-format on
    }

    static int drawImage(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 3);
            const auto tint = haylen::lua::Stack::read<haylen::math::Color>(L, 4);
            client.drawImage(path, bounds, tint);
            return 0;
        });
        // clang-format on
    }

    static int pushClip(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 2);
            const auto radius = haylen::lua::Stack::read<float>(L, 3);
            client.pushClip(bounds, radius);
            return 0;
        });
        // clang-format on
    }

    static int popClip(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.popClip();
            return 0;
        });
        // clang-format on
    }

    static int drawBox(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto part = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 3);
            client.drawBox(part, bounds);
            return 0;
        });
        // clang-format on
    }

    static int getTextColor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto part = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getTextColor(part);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getStyleColor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto part = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto property = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getStyleColor(part, property);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getStyleNumber(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto part = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto property = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getStyleNumber(part, property);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int drawParagraph(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 2);
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto font = haylen::lua::Stack::read<haylen::ui::PainterClient::FontRole>(L, 4);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 5);
            const auto align = haylen::lua::Stack::read<haylen::ui::PainterClient::TextAlignment>(L, 6);
            client.drawParagraph(bounds, text, font, color, align);
            return 0;
        });
        // clang-format on
    }

    static int getFont(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto font = haylen::lua::Stack::read<haylen::ui::PainterClient::FontRole>(L, 2);
            const auto result = client.getFont(font);
            pushUiPainterFont(L, result);
            return 1;
        });
        // clang-format on
    }

    static int drawList(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PainterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto list = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto origin = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            client.drawList(list, origin);
            return 0;
        });
        // clang-format on
    }

    static void pushUiPainterFont(lua_State* L, const haylen::ui::PainterClient::Font& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.family);
        lua_setfield(L, -2, "family");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.bold);
        lua_setfield(L, -2, "bold");
        haylen::lua::Stack::push(L, value.italic);
        lua_setfield(L, -2, "italic");
    }
};

} // namespace haylen::lua::ui
