// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f0db3813f96112cfcc9aed17bb595c4427ebace4e5c7979ac70e04b3a56e953b`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/PainterClient.hpp"
#include "haylen/ui/PainterProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.Painter` that a Lua table gives, calling the method of the table with the name of each function. What a kind of node or a layer of a plugin draws with, in units of the UI, which the UI hands it for the duration of the call that paints. The UI records what it draws and replays it in the place of the node or the layer, inside the clips of the areas that scroll around it.
class ScriptedPainterProvider final : public haylen::ui::PainterProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPainterProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Painter";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"fillRect", "strokeRect", "fillCircle", "drawLine", "drawText", "drawImage", "pushClip", "popClip", "drawBox", "getTextColor", "getStyleColor", "getStyleNumber"});
    }

    void fillRect(haylen::math::Rect2D bounds, float radius, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("fillRect", [&](lua_State* L) {
                haylen::lua::Stack::push(L, bounds);
                haylen::lua::Stack::push(L, radius);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 3, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void strokeRect(haylen::math::Rect2D bounds, float radius, float width, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("strokeRect", [&](lua_State* L) {
                haylen::lua::Stack::push(L, bounds);
                haylen::lua::Stack::push(L, radius);
                haylen::lua::Stack::push(L, width);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 4, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void fillCircle(haylen::math::Vec2 center, float radius, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("fillCircle", [&](lua_State* L) {
                haylen::lua::Stack::push(L, center);
                haylen::lua::Stack::push(L, radius);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 3, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void drawLine(haylen::math::Vec2 from, haylen::math::Vec2 to, float width, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawLine", [&](lua_State* L) {
                haylen::lua::Stack::push(L, from);
                haylen::lua::Stack::push(L, to);
                haylen::lua::Stack::push(L, width);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 4, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void drawText(haylen::math::Rect2D bounds, std::string_view text, haylen::math::Color color) override {
        // clang-format off
        runMethod("drawText", [&](lua_State* L) {
            haylen::lua::Stack::push(L, bounds);
            haylen::lua::Stack::push(L, text);
            haylen::lua::Stack::push(L, color);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void drawImage(std::string_view path, haylen::math::Rect2D bounds, haylen::math::Color tint) override {
        // clang-format off
        runMethod("drawImage", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            haylen::lua::Stack::push(L, bounds);
            haylen::lua::Stack::push(L, tint);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void pushClip(haylen::math::Rect2D bounds, float radius) noexcept override {
        try {
            // clang-format off
            runMethod("pushClip", [&](lua_State* L) {
                haylen::lua::Stack::push(L, bounds);
                haylen::lua::Stack::push(L, radius);
                callMethod(L, 2, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void popClip() override {
        // clang-format off
        runMethod("popClip", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void drawBox(std::string_view part, haylen::math::Rect2D bounds) override {
        // clang-format off
        runMethod("drawBox", [&](lua_State* L) {
            haylen::lua::Stack::push(L, part);
            haylen::lua::Stack::push(L, bounds);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::math::Color getTextColor(std::string_view part) override {
        haylen::math::Color result{};
        // clang-format off
        runMethod("getTextColor", [&](lua_State* L) {
            haylen::lua::Stack::push(L, part);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<haylen::math::Color>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::math::Color getStyleColor(std::string_view part, std::string_view property) override {
        haylen::math::Color result{};
        // clang-format off
        runMethod("getStyleColor", [&](lua_State* L) {
            haylen::lua::Stack::push(L, part);
            haylen::lua::Stack::push(L, property);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<haylen::math::Color>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] float getStyleNumber(std::string_view part, std::string_view property) override {
        float result{};
        // clang-format off
        runMethod("getStyleNumber", [&](lua_State* L) {
            haylen::lua::Stack::push(L, part);
            haylen::lua::Stack::push(L, property);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<float>(L, -1);
        });
        // clang-format on
        return result;
    }

    void drawParagraph(haylen::math::Rect2D bounds, std::string_view text, haylen::ui::PainterClient::FontRole font, haylen::math::Color color, haylen::ui::PainterClient::TextAlignment align) override {
        // clang-format off
        const bool given = tryMethod("drawParagraph", [&](lua_State* L) {
            haylen::lua::Stack::push(L, bounds);
            haylen::lua::Stack::push(L, text);
            haylen::lua::Stack::push(L, font);
            haylen::lua::Stack::push(L, color);
            haylen::lua::Stack::push(L, align);
            callMethod(L, 5, 0);
        });
        // clang-format on
        if (!given) {
            haylen::ui::PainterProvider::drawParagraph(bounds, text, font, color, align);
        }
    }

    [[nodiscard]] haylen::ui::PainterClient::Font getFont(haylen::ui::PainterClient::FontRole font) override {
        results.clear();
        haylen::ui::PainterClient::Font result{};
        // clang-format off
        const bool given = tryMethod("getFont", [&](lua_State* L) {
            haylen::lua::Stack::push(L, font);
            callMethod(L, 1, 1);
            result = readUiPainterFont(L, -1, results);
        });
        // clang-format on
        if (!given) {
            return haylen::ui::PainterProvider::getFont(font);
        }
        return result;
    }

    void drawList(HaylenHandle list, haylen::math::Vec2 origin) override {
        // clang-format off
        const bool given = tryMethod("drawList", [&](lua_State* L) {
            haylen::lua::Stack::push(L, list);
            haylen::lua::Stack::push(L, origin);
            callMethod(L, 2, 0);
        });
        // clang-format on
        if (!given) {
            haylen::ui::PainterProvider::drawList(list, origin);
        }
    }

  private:
    [[nodiscard]] static haylen::ui::PainterClient::Font readUiPainterFont(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::PainterClient::Font result;
        haylen::lua::ContractValues::readField(L, table, "family", [&] { result.family = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "size", [&] { result.size = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bold", [&] { result.bold = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "italic", [&] { result.italic = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::ui
