// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3fb8ccb192882d2af60dc1ff3a32535f763881728659f2d31ae0f28bf1722b8f`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "haylen/platform/TextInputProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.TextInput` that a Lua table gives, calling the method of the table with the name of each function. The text input of the system, which edits the text field that the UI focuses, with the software keyboard and the input methods of the system, and hands back what the person types as the `textEdited` and `textAction` events of `haylen.platform.EventQueue`, the commands of its edit menu as `textCommand` and the values that it fills into the fields of a form as `textAutofilled`. Rectangles are in framebuffer pixels and text ranges count code points. The runtime of a platform provides it where the system has a text input of its own.
class ScriptedTextInputProvider final : public haylen::platform::TextInputProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTextInputProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.TextInput";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"isNative", "edit", "finish", "setVisibleFields", "submitForm", "showEditMenu", "hideEditMenu"});
    }

    [[nodiscard]] bool isNative() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isNative", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void edit(const haylen::platform::TextInputClient::Field& field) override {
        // clang-format off
        runMethod("edit", [&](lua_State* L) {
            pushPlatformTextInputField(L, field);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void finish() noexcept override {
        try {
            // clang-format off
            runMethod("finish", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setVisibleFields(std::span<const HaylenPlatformTextInputField> fields, float tapSlop) override {
        // clang-format off
        runMethod("setVisibleFields", [&](lua_State* L) {
            pushPlatformTextInputFieldList(L, fields);
            haylen::lua::Stack::push(L, tapSlop);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void submitForm(std::uint64_t form) noexcept override {
        try {
            // clang-format off
            runMethod("submitForm", [&](lua_State* L) {
                haylen::lua::Stack::push(L, form);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void showEditMenu(std::uint64_t field, haylen::math::Rect2D target, std::span<const uint32_t> commands) override {
        // clang-format off
        runMethod("showEditMenu", [&](lua_State* L) {
            haylen::lua::Stack::push(L, field);
            haylen::lua::Stack::push(L, target);
            pushPlatformTextInputEditCommandList(L, commands);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void hideEditMenu() noexcept override {
        try {
            // clang-format off
            runMethod("hideEditMenu", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] bool isOpenedAtEnd() noexcept override {
        bool result{};
        try {
            // clang-format off
            const bool given = tryMethod("isOpenedAtEnd", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
            if (!given) {
                return haylen::platform::TextInputProvider::isOpenedAtEnd();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void pushPlatformTextInputEditCommandList(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, static_cast<haylen::platform::TextInputClient::EditCommand>(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformTextInputField(lua_State* L, const haylen::platform::TextInputClient::Field& value) {
        lua_createtable(L, 0, 20);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.revision);
        lua_setfield(L, -2, "revision");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
        haylen::lua::Stack::push(L, value.selectionStart);
        lua_setfield(L, -2, "selectionStart");
        haylen::lua::Stack::push(L, value.selectionEnd);
        lua_setfield(L, -2, "selectionEnd");
        haylen::lua::Stack::push(L, value.selectionBackward);
        lua_setfield(L, -2, "selectionBackward");
        haylen::lua::Stack::push(L, value.bounds);
        lua_setfield(L, -2, "bounds");
        haylen::lua::Stack::push(L, value.caret);
        lua_setfield(L, -2, "caret");
        haylen::lua::Stack::push(L, value.keyboard);
        lua_setfield(L, -2, "keyboard");
        haylen::lua::Stack::push(L, value.returnKey);
        lua_setfield(L, -2, "returnKey");
        haylen::lua::Stack::push(L, value.capitalization);
        lua_setfield(L, -2, "capitalization");
        haylen::lua::Stack::push(L, value.autocorrect);
        lua_setfield(L, -2, "autocorrect");
        haylen::lua::Stack::push(L, value.maxLength);
        lua_setfield(L, -2, "maxLength");
        haylen::lua::Stack::push(L, value.contentType);
        lua_setfield(L, -2, "contentType");
        haylen::lua::Stack::push(L, value.form);
        lua_setfield(L, -2, "form");
        haylen::lua::Stack::push(L, value.windowStart);
        lua_setfield(L, -2, "windowStart");
        haylen::lua::Stack::push(L, value.choosing);
        lua_setfield(L, -2, "choosing");
        haylen::lua::Stack::push(L, value.rowMoves);
        lua_setfield(L, -2, "rowMoves");
        haylen::lua::Stack::push(L, value.canUndo);
        lua_setfield(L, -2, "canUndo");
        haylen::lua::Stack::push(L, value.canRedo);
        lua_setfield(L, -2, "canRedo");
    }

    static void pushPlatformTextInputFieldList(lua_State* L, std::span<const HaylenPlatformTextInputField> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformTextInputField(L, haylen::platform::TextInputClient::Field::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::platform
