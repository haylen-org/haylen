// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8437bd2064388a682ec1d8960230990f85fc32f78993f4e830545f6c05b9316a`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewProvider.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.NativeView` that a Lua table gives, calling the method of the table with the name of each function. One view of `haylen.platform.NativeViews`, which the engine drives on the frame thread. The one who made it lets it go once with `release`, which removes the view without reporting anything more, and no call reaches it after that.
class ScriptedNativeViewProvider final : public haylen::platform::NativeViewProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNativeViewProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.NativeView";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"update"});
    }

    void update(const haylen::platform::NativeViewClient::Frame& frame) override {
        // clang-format off
        runMethod("update", [&](lua_State* L) {
            pushPlatformNativeViewFrame(L, frame);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setParams(std::string_view params) override {
        // clang-format off
        const bool given = tryMethod("setParams", [&](lua_State* L) {
            haylen::lua::Stack::push(L, params);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::platform::NativeViewProvider::setParams(params);
        }
    }

    void pointer(const haylen::platform::NativeViewClient::Pointer& pointer) override {
        // clang-format off
        const bool given = tryMethod("pointer", [&](lua_State* L) {
            pushPlatformNativeViewPointer(L, pointer);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::platform::NativeViewProvider::pointer(pointer);
        }
    }

    void key(const haylen::platform::NativeViewClient::Key& key) override {
        // clang-format off
        const bool given = tryMethod("key", [&](lua_State* L) {
            pushPlatformNativeViewKey(L, key);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::platform::NativeViewProvider::key(key);
        }
    }

    void text(std::string_view text) noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("text", [&](lua_State* L) {
                haylen::lua::Stack::push(L, text);
                callMethod(L, 1, 0);
            });
            // clang-format on
            if (!given) {
                haylen::platform::NativeViewProvider::text(text);
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void focus(haylen::platform::NativeViewClient::FocusEntry entry) noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("focus", [&](lua_State* L) {
                haylen::lua::Stack::push(L, entry);
                callMethod(L, 1, 0);
            });
            // clang-format on
            if (!given) {
                haylen::platform::NativeViewProvider::focus(entry);
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void blur() noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("blur", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
            if (!given) {
                haylen::platform::NativeViewProvider::blur();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                static_cast<void>(tryMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                }));
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }

  private:
    static void pushPlatformNativeViewFrame(lua_State* L, const haylen::platform::NativeViewClient::Frame& value) {
        lua_createtable(L, 0, 11);
        haylen::lua::Stack::push(L, value.rect);
        lua_setfield(L, -2, "rect");
        haylen::lua::Stack::push(L, value.linear);
        lua_setfield(L, -2, "linear");
        haylen::lua::Stack::push(L, value.translation);
        lua_setfield(L, -2, "translation");
        haylen::lua::Stack::push(L, value.clip);
        lua_setfield(L, -2, "clip");
        haylen::lua::Stack::push(L, value.radii);
        lua_setfield(L, -2, "radii");
        haylen::lua::Stack::push(L, value.opacity);
        lua_setfield(L, -2, "opacity");
        haylen::lua::Stack::push(L, value.visible);
        lua_setfield(L, -2, "visible");
        haylen::lua::Stack::push(L, value.layer);
        lua_setfield(L, -2, "layer");
        pushRectList(L, value.touchRegions);
        lua_setfield(L, -2, "touchRegions");
        haylen::lua::Stack::push(L, value.dragsHorizontally);
        lua_setfield(L, -2, "dragsHorizontally");
        haylen::lua::Stack::push(L, value.dragsVertically);
        lua_setfield(L, -2, "dragsVertically");
    }

    static void pushPlatformNativeViewKey(lua_State* L, const haylen::platform::NativeViewClient::Key& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.key);
        lua_setfield(L, -2, "key");
        haylen::lua::Stack::push(L, value.down);
        lua_setfield(L, -2, "down");
        haylen::lua::Stack::push(L, value.repeat);
        lua_setfield(L, -2, "repeat");
        pushPlatformNativeViewModifiers(L, value.modifiers);
        lua_setfield(L, -2, "modifiers");
    }

    static void pushPlatformNativeViewModifiers(lua_State* L, const haylen::platform::NativeViewClient::Modifiers& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.shift);
        lua_setfield(L, -2, "shift");
        haylen::lua::Stack::push(L, value.control);
        lua_setfield(L, -2, "control");
        haylen::lua::Stack::push(L, value.alt);
        lua_setfield(L, -2, "alt");
        haylen::lua::Stack::push(L, value.super);
        lua_setfield(L, -2, "super");
    }

    static void pushPlatformNativeViewPointer(lua_State* L, const haylen::platform::NativeViewClient::Pointer& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.phase);
        lua_setfield(L, -2, "phase");
        haylen::lua::Stack::push(L, value.device);
        lua_setfield(L, -2, "device");
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.button);
        lua_setfield(L, -2, "button");
        haylen::lua::Stack::push(L, value.scroll);
        lua_setfield(L, -2, "scroll");
        haylen::lua::Stack::push(L, value.precise);
        lua_setfield(L, -2, "precise");
        pushPlatformNativeViewModifiers(L, value.modifiers);
        lua_setfield(L, -2, "modifiers");
    }

    static void pushRectList(lua_State* L, std::span<const HaylenRect> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::platform
