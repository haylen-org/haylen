// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f55d16befe6c71b11297f266f7122c162c18074468551dfe9882b1d45e767425`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/input/RecognizerClient.hpp"
#include "haylen/input/TouchPhase.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::input {

// The client of the interface `haylen.input.Recognizer` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A recognizer of gestures that a plugin implements, which reads the fingers and the mouse of each frame and emits the gestures it recognizes through `haylen.input.Recognizers`.
class RecognizerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.Recognizer";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"update", &update},
            {"cancel", &cancel},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecognizerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto frame = readInputRecognizerFrame(L, 2, storage);
            client.update(frame);
            return 0;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecognizerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.cancel();
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::input::RecognizerClient::Finger readInputRecognizerFinger(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::RecognizerClient::Finger result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "start", [&] { result.start = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "phase", [&] { result.phase = haylen::lua::Stack::read<haylen::input::TouchPhase>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "duration", [&] { result.duration = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "travel", [&] { result.travel = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenInputRecognizerFinger> readInputRecognizerFingerList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenInputRecognizerFinger> items = storage.makeItems<HaylenInputRecognizerFinger>(count);
        const std::span<haylen::input::RecognizerClient::Finger> values = storage.makeItems<haylen::input::RecognizerClient::Finger>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readInputRecognizerFinger(L, -1); });
            items[position] = haylen::input::RecognizerClient::Finger::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::input::RecognizerClient::Frame readInputRecognizerFrame(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::RecognizerClient::Frame result;
        haylen::lua::ContractValues::readField(L, table, "seconds", [&] { result.seconds = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "fingers", [&] { result.fingers = readInputRecognizerFingerList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "mouseDown", [&] { result.mouseDown = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "mousePosition", [&] { result.mousePosition = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::input
