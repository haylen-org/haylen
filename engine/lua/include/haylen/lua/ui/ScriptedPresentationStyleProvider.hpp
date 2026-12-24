// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `31198c40d24cbcc42562feeb2c74bd8ce9daae41bdf2b46d83d6d9c6b1232c7c`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/PresentationStyleClient.hpp"
#include "haylen/ui/PresentationStyleProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.PresentationStyle` that a Lua table gives, calling the method of the table with the name of each function. How the presentations of a style lay out, look and move, which `haylen.ui.PresentationStyles` keeps by name, such as a panel that slides in from the end edge. The navigation reads the traits of the style once as it presents a screen, and in every frame that the presentation draws asks whether the style becomes another one on that frame, then asks the layout of the style it shows as.
class ScriptedPresentationStyleProvider final : public haylen::ui::PresentationStyleProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPresentationStyleProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.PresentationStyle";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"describe", "layout"});
    }

    [[nodiscard]] haylen::ui::PresentationStyleClient::Traits describe() override {
        results.clear();
        haylen::ui::PresentationStyleClient::Traits result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readUiPresentationStyleTraits(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view adapt(const haylen::ui::PresentationStyleClient::Frame& frame) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        const bool given = tryMethod("adapt", [&](lua_State* L) {
            pushUiPresentationStyleFrame(L, frame);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        if (!given) {
            return haylen::ui::PresentationStyleProvider::adapt(frame);
        }
        return result;
    }

    [[nodiscard]] haylen::ui::PresentationStyleClient::Layout layout(const haylen::ui::PresentationStyleClient::Frame& frame) override {
        haylen::ui::PresentationStyleClient::Layout result{};
        // clang-format off
        runMethod("layout", [&](lua_State* L) {
            pushUiPresentationStyleFrame(L, frame);
            callMethod(L, 1, 1);
            result = readUiPresentationStyleLayout(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushUiPresentationStyleFrame(lua_State* L, const haylen::ui::PresentationStyleClient::Frame& value) {
        lua_createtable(L, 0, 18);
        haylen::lua::Stack::push(L, value.display);
        lua_setfield(L, -2, "display");
        haylen::lua::Stack::push(L, value.safe);
        lua_setfield(L, -2, "safe");
        haylen::lua::Stack::push(L, value.pointsPerUnit);
        lua_setfield(L, -2, "pointsPerUnit");
        haylen::lua::Stack::push(L, value.radius);
        lua_setfield(L, -2, "radius");
        haylen::lua::Stack::push(L, value.contentHeight);
        lua_setfield(L, -2, "contentHeight");
        haylen::lua::Stack::push(L, value.anchored);
        lua_setfield(L, -2, "anchored");
        haylen::lua::Stack::push(L, value.anchor);
        lua_setfield(L, -2, "anchor");
        haylen::lua::Stack::push(L, value.rightToLeft);
        lua_setfield(L, -2, "rightToLeft");
        haylen::lua::Stack::push(L, value.compact);
        lua_setfield(L, -2, "compact");
        haylen::lua::Stack::push(L, value.offset);
        lua_setfield(L, -2, "offset");
        haylen::lua::Stack::push(L, value.top);
        lua_setfield(L, -2, "top");
        haylen::lua::Stack::push(L, value.highest);
        lua_setfield(L, -2, "highest");
        haylen::lua::Stack::push(L, value.lowest);
        lua_setfield(L, -2, "lowest");
        haylen::lua::Stack::push(L, value.modal);
        lua_setfield(L, -2, "modal");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.maxWidth);
        lua_setfield(L, -2, "maxWidth");
        haylen::lua::Stack::push(L, value.maxHeight);
        lua_setfield(L, -2, "maxHeight");
        haylen::lua::Stack::push(L, value.grabber);
        lua_setfield(L, -2, "grabber");
    }

    [[nodiscard]] static haylen::ui::PresentationStyleClient::Layout readUiPresentationStyleLayout(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::PresentationStyleClient::Layout result;
        haylen::lua::ContractValues::readField(L, table, "area", [&] { result.area = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "surface", [&] { result.surface = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "radii", [&] { result.radii = haylen::lua::Stack::read<haylen::math::Vec4>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "grabber", [&] { result.grabber = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "arrow", [&] { result.arrow = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "arrowTip", [&] { result.arrowTip = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "arrowUp", [&] { result.arrowUp = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "behindScale", [&] { result.behindScale = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "backdrop", [&] { result.backdrop = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "shadow", [&] { result.shadow = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "background", [&] { result.background = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "drag", [&] { result.drag = haylen::lua::Stack::read<haylen::ui::PresentationStyleClient::Drag>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::PresentationStyleClient::Traits readUiPresentationStyleTraits(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::PresentationStyleClient::Traits result;
        haylen::lua::ContractValues::readField(L, table, "effect", [&] { result.effect = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "duration", [&] { result.duration = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "modeless", [&] { result.modeless = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "anchored", [&] { result.anchored = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::ui
