// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d9ac8cd45f98db4891b526f1cea529af4f1208425f7efcd4e7728c6cb59966af`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/DisplaysClient.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/SystemStateClient.hpp"
#include "haylen/platform/TextInputClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.EventQueue` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The events of the window and of the player that the runtime of every platform hands the engine: keys, text, the mouse, touches, the edits of native text fields and what happens to the window and the app. Positions are in the pixels of the framebuffer. The engine provides it, and the runtime of every platform posts the events it receives from any thread.
class EventQueueClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.EventQueue";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"post", &post},
            {"handle", &handle},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int post(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::EventQueueClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto event = readPlatformEventQueueEvent(L, 2, storage);
            client.post(event);
            return 0;
        });
        // clang-format on
    }

    static int handle(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::EventQueueClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto event = readPlatformEventQueueEvent(L, 2, storage);
            client.handle(event);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::EventQueueClient::Event readPlatformEventQueueEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::EventQueueClient::Event result;
        lua_getfield(L, table, "type");
        if (!lua_isnil(L, -1)) {
            result.type = haylen::lua::Stack::read<haylen::platform::EventQueueClient::Type>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "key");
        if (!lua_isnil(L, -1)) {
            result.key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "repeat");
        if (!lua_isnil(L, -1)) {
            result.repeat = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "typedOnScreen");
        if (!lua_isnil(L, -1)) {
            result.typedOnScreen = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fromBackButton");
        if (!lua_isnil(L, -1)) {
            result.fromBackButton = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "shift");
        if (!lua_isnil(L, -1)) {
            result.shift = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "control");
        if (!lua_isnil(L, -1)) {
            result.control = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "alt");
        if (!lua_isnil(L, -1)) {
            result.alt = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "super");
        if (!lua_isnil(L, -1)) {
            result.super = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "character");
        if (!lua_isnil(L, -1)) {
            result.character = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "mouseButton");
        if (!lua_isnil(L, -1)) {
            result.mouseButton = haylen::lua::Stack::read<haylen::platform::EventQueueClient::MouseButton>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fromTouch");
        if (!lua_isnil(L, -1)) {
            result.fromTouch = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fromPen");
        if (!lua_isnil(L, -1)) {
            result.fromPen = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pen");
        if (!lua_isnil(L, -1)) {
            result.pen = readPlatformEventQueuePen(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "delta");
        if (!lua_isnil(L, -1)) {
            result.delta = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "rawDelta");
        if (!lua_isnil(L, -1)) {
            result.rawDelta = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scroll");
        if (!lua_isnil(L, -1)) {
            result.scroll = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "preciseScroll");
        if (!lua_isnil(L, -1)) {
            result.preciseScroll = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scrollPhase");
        if (!lua_isnil(L, -1)) {
            result.scrollPhase = haylen::lua::Stack::read<haylen::platform::DisplaysClient::ScrollPhase>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "touches");
        if (!lua_isnil(L, -1)) {
            result.touches = readPlatformEventQueueTouchPointList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "field");
        if (!lua_isnil(L, -1)) {
            result.field = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "revision");
        if (!lua_isnil(L, -1)) {
            result.revision = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "text");
        if (!lua_isnil(L, -1)) {
            result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "selectionStart");
        if (!lua_isnil(L, -1)) {
            result.selectionStart = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "selectionEnd");
        if (!lua_isnil(L, -1)) {
            result.selectionEnd = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "compositionStart");
        if (!lua_isnil(L, -1)) {
            result.compositionStart = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "compositionEnd");
        if (!lua_isnil(L, -1)) {
            result.compositionEnd = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "textAction");
        if (!lua_isnil(L, -1)) {
            result.textAction = haylen::lua::Stack::read<haylen::platform::EventQueueClient::TextAction>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "textCommand");
        if (!lua_isnil(L, -1)) {
            result.textCommand = haylen::lua::Stack::read<haylen::platform::TextInputClient::EditCommand>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "keyboardFrame");
        if (!lua_isnil(L, -1)) {
            result.keyboardFrame = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "online");
        if (!lua_isnil(L, -1)) {
            result.online = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "memoryLevel");
        if (!lua_isnil(L, -1)) {
            result.memoryLevel = haylen::lua::Stack::read<haylen::platform::SystemStateClient::MemoryLevel>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "output");
        if (!lua_isnil(L, -1)) {
            result.output = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "display");
        if (!lua_isnil(L, -1)) {
            result.display = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::EventQueueClient::Pen readPlatformEventQueuePen(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::EventQueueClient::Pen result;
        lua_getfield(L, table, "pressure");
        if (!lua_isnil(L, -1)) {
            result.pressure = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "tilt");
        if (!lua_isnil(L, -1)) {
            result.tilt = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "rotation");
        if (!lua_isnil(L, -1)) {
            result.rotation = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::EventQueueClient::TouchPoint readPlatformEventQueueTouchPoint(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::EventQueueClient::TouchPoint result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "changed");
        if (!lua_isnil(L, -1)) {
            result.changed = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fromPen");
        if (!lua_isnil(L, -1)) {
            result.fromPen = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pen");
        if (!lua_isnil(L, -1)) {
            result.pen = readPlatformEventQueuePen(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformEventQueueTouchPoint> readPlatformEventQueueTouchPointList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformEventQueueTouchPoint> items = storage.makeItems<HaylenPlatformEventQueueTouchPoint>(count);
        const std::span<haylen::platform::EventQueueClient::TouchPoint> values = storage.makeItems<haylen::platform::EventQueueClient::TouchPoint>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readPlatformEventQueueTouchPoint(L, -1);
            items[position] = haylen::platform::EventQueueClient::TouchPoint::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::platform
