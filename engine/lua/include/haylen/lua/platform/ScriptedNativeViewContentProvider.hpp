// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bbfc32de324ee551689d2cf48a7ad1ecc56efb85bc1e83decc67e73b3e7c2c27`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewContentProvider.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.NativeViewContent` that a Lua table gives, calling the method of the table with the name of each function. The content of one native view that a `haylen.platform.NativeViewMaker` made, which the platform drives on the frame thread and lets go once with `release`, after which no call reaches it.
class ScriptedNativeViewContentProvider final : public haylen::platform::NativeViewContentProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNativeViewContentProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.NativeViewContent";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::uint64_t getWindow() noexcept override {
        std::uint64_t result{};
        try {
            // clang-format off
            const bool given = tryMethod("getWindow", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
            });
            // clang-format on
            if (!given) {
                return haylen::platform::NativeViewContentProvider::getWindow();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view getAccessible() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            const bool given = tryMethod("getAccessible", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
            if (!given) {
                return haylen::platform::NativeViewContentProvider::getAccessible();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setParams(std::string_view params) noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("setParams", [&](lua_State* L) {
                haylen::lua::Stack::push(L, params);
                callMethod(L, 1, 0);
            });
            // clang-format on
            if (!given) {
                haylen::platform::NativeViewContentProvider::setParams(params);
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setVisible(bool visible) noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("setVisible", [&](lua_State* L) {
                haylen::lua::Stack::push(L, visible);
                callMethod(L, 1, 0);
            });
            // clang-format on
            if (!given) {
                haylen::platform::NativeViewContentProvider::setVisible(visible);
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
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
            haylen::platform::NativeViewContentProvider::pointer(pointer);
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
            haylen::platform::NativeViewContentProvider::key(key);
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
                haylen::platform::NativeViewContentProvider::text(text);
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
                haylen::platform::NativeViewContentProvider::focus(entry);
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                runMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                });
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }

  private:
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
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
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

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
