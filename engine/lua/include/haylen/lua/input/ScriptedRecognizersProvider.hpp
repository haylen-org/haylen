// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `73faec7ee710006659ac0163c5a4b3e476a51fff132c35ff8a86135b3018f98d`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/input/RecognizerClient.hpp"
#include "haylen/input/RecognizersClient.hpp"
#include "haylen/input/RecognizersProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::input {

// The provider of the service `haylen.input.Recognizers` that a Lua table gives, calling the method of the table with the name of each function. The recognizers of gestures that plugins add, which run in each frame after the recognizer of the taps, double taps, long presses, swipes and pinches of the engine, and whose gestures the app reads in that frame next to those of the engine. Each recognizer names the types of the gestures that it emits, which no other recognizer names.
class ScriptedRecognizersProvider final : public haylen::input::RecognizersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedRecognizersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.Recognizers";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "emit", "listen"});
    }

    HaylenHandle add(haylen::input::RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, recognizer.getObject(), "haylen.input.Recognizer", &lent);
            pushStringList(L, types);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle recognizer) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, recognizer);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void emit(HaylenHandle recognizer, const haylen::input::RecognizersClient::Gesture& gesture) override {
        // clang-format off
        runMethod("emit", [&](lua_State* L) {
            haylen::lua::Stack::push(L, recognizer);
            pushInputRecognizersGesture(L, gesture);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void listen(HaylenCallback heard, HaylenOwner owner) override {
        // clang-format off
        runMethod("listen", [&](lua_State* L) {
            haylen::lua::ContractValues::pushCallback(L, heard, &callInputRecognizersGesture);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    static void callInputRecognizersGesture(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::input::RecognizersClient::Gesture value = readInputRecognizersGesture(L, index, storage);
        const HaylenInputRecognizersGesture converted = haylen::input::RecognizersClient::Gesture::toC(value);
        callback.invoke(converted.header);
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

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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
};

} // namespace haylen::lua::input
