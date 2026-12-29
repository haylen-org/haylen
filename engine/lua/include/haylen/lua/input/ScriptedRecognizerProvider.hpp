// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e8391ecf9c12aa62887c7ab1a9b429357a966f061f6326328dc93e472fd85fd3`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/input/RecognizerClient.hpp"
#include "haylen/input/RecognizerProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::input {

// The provider of the interface `haylen.input.Recognizer` that a Lua table gives, calling the method of the table with the name of each function. A recognizer of gestures that a plugin implements, which reads the fingers and the mouse of each frame and emits the gestures it recognizes through `haylen.input.Recognizers`.
class ScriptedRecognizerProvider final : public haylen::input::RecognizerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedRecognizerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.Recognizer";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"update", "cancel"});
    }

    void update(const haylen::input::RecognizerClient::Frame& frame) override {
        // clang-format off
        runMethod("update", [&](lua_State* L) {
            pushInputRecognizerFrame(L, frame);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void cancel() override {
        // clang-format off
        runMethod("cancel", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

  private:
    static void pushInputRecognizerFinger(lua_State* L, const haylen::input::RecognizerClient::Finger& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.start);
        lua_setfield(L, -2, "start");
        haylen::lua::Stack::push(L, value.phase);
        lua_setfield(L, -2, "phase");
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
        haylen::lua::Stack::push(L, value.travel);
        lua_setfield(L, -2, "travel");
    }

    static void pushInputRecognizerFingerList(lua_State* L, std::span<const HaylenInputRecognizerFinger> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushInputRecognizerFinger(L, haylen::input::RecognizerClient::Finger::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushInputRecognizerFrame(lua_State* L, const haylen::input::RecognizerClient::Frame& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
        pushInputRecognizerFingerList(L, value.fingers);
        lua_setfield(L, -2, "fingers");
        haylen::lua::Stack::push(L, value.mouseDown);
        lua_setfield(L, -2, "mouseDown");
        haylen::lua::Stack::push(L, value.mousePosition);
        lua_setfield(L, -2, "mousePosition");
    }
};

} // namespace haylen::lua::input
