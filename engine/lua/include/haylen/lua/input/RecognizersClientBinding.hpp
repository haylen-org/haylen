// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7cc988b910febe5711f5c8f411361961b3ae57ad025e51a0634618b2d98dd1f6`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/RecognizerClient.hpp"
#include "haylen/input/RecognizersClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/input/ScriptedRecognizerProvider.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.Recognizers` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The recognizers of gestures that plugins add, which run in each frame after the recognizer of the taps, double taps, long presses, swipes and pinches of the engine, and whose gestures the app reads in that frame next to those of the engine. Each recognizer names the types of the gestures that it emits, which no other recognizer names.
class RecognizersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.Recognizers";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"add", &add},
            {"remove", &remove},
            {"emit", &emit},
            {"listen", &listen},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecognizersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto recognizer = readInputRecognizerObject(L, 2, storage);
            const auto types = readStringList(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(recognizer, types, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecognizersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto recognizer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(recognizer);
            return 0;
        });
        // clang-format on
    }

    static int emit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecognizersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto recognizer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto gesture = readInputRecognizersGesture(L, 3, storage);
            client.emit(recognizer, gesture);
            return 0;
        });
        // clang-format on
    }

    static int listen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecognizersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto heard = haylen::lua::ContractValues::readCallback(L, 2, &pushCInputRecognizersGesture, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            storage.handCallbacks();
            client.listen(heard, owner);
            return 0;
        });
        // clang-format on
    }

    static void pushCInputRecognizersGesture(lua_State* L, const void* value) {
        pushInputRecognizersGesture(L, haylen::core::ContractStruct::read<haylen::input::RecognizersClient::Gesture>(value));
    }

    static void pushInputRecognizersGesture(lua_State* L, const haylen::input::RecognizersClient::Gesture& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.delta);
        lua_setfield(L, -2, "delta");
        haylen::lua::Stack::push(L, value.scale);
        lua_setfield(L, -2, "scale");
        haylen::lua::Stack::push(L, value.rotation);
        lua_setfield(L, -2, "rotation");
    }

    [[nodiscard]] static haylen::input::RecognizerClient readInputRecognizerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.input.Recognizer", object)) {
            return haylen::input::RecognizerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::input::ScriptedRecognizerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.input.Recognizer", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::input::RecognizerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.input.Recognizer");
        return haylen::input::RecognizerClient();
    }

    [[nodiscard]] static haylen::input::RecognizersClient::Gesture readInputRecognizersGesture(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::RecognizersClient::Gesture result;
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "delta", [&] { result.delta = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "scale", [&] { result.scale = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rotation", [&] { result.rotation = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::input
