// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f81d73cbd2dd623183e3ab40071a1d4f9ddb8f6fc943f392a9fdebf611aba157`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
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

    [[nodiscard]] HaylenHandle add(haylen::input::RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner) override {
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

  private:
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
};

} // namespace haylen::lua::input
