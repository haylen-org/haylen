#include "platform/SystemBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EventsBinding.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/License.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "platform/SystemAnswerBinding.hpp"

namespace haylen::lua::platform {

int SystemBinding::info(lua_State* L) {
    lua::JsonConverter::push(L, lua::Runtime::getEngine(L).getSystem().getInfo().toJson());
    return 1;
}

int SystemBinding::theme(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Theme>::name(lua::Runtime::getEngine(L).getSystem().getTheme()));
    return 1;
}

void SystemBinding::pushLanguagesChanged(lua_State* L, const haylen::platform::System::SystemLanguagesChanged& event) {
    lua_createtable(L, 0, 1);
    lua_createtable(L, static_cast<int>(event.languages.size()), 0);
    for (std::size_t index = 0; index < event.languages.size(); ++index) {
        lua::Stack::push(L, event.languages[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "languages");
}

int SystemBinding::languages(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getSystem().getLanguages());
    return 1;
}

int SystemBinding::battery(lua_State* L) {
    lua::JsonConverter::push(L, lua::Runtime::getEngine(L).getSystem().getBattery().toJson());
    return 1;
}

// Returns whether the power saving mode of the system is on, or nil where the platform does not tell.
int SystemBinding::powerSaving(lua_State* L) {
    const std::optional<bool> enabled = lua::Runtime::getEngine(L).getSystem().getPowerSaving();
    if (!enabled) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *enabled);
    return 1;
}

int SystemBinding::thermalState(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::ThermalState>::name(lua::Runtime::getEngine(L).getSystem().getThermalState()));
    return 1;
}

// Returns the IANA name of the time zone, or nil where the platform does not tell.
int SystemBinding::timeZone(lua_State* L) {
    const std::string& zone = lua::Runtime::getEngine(L).getSystem().getTimeZone();
    if (zone.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, zone);
    return 1;
}

// Returns a promise that resolves on a later frame with the text on the clipboard.
int SystemBinding::clipboard(lua_State* L) {
    lua::Promise::checkOptions(L, 1);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    engine.getSystem().readClipboard([&engine, promise](haylen::platform::SystemAnswer answer, std::string text) { SystemAnswerBinding::settle(engine, promise, answer, std::move(text)); });
    promise.tie(L, 1, "system.readClipboardAsync");
    promise.push(L);
    return 1;
}

// Returns a promise that resolves on a later frame once the text reached the clipboard. A write that the owner or the cancellation gives up may still reach the clipboard, since the system cannot take it back.
int SystemBinding::setClipboard(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const auto text = lua::Stack::read<std::string_view>(L, 1);
    lua::Promise::checkOptions(L, 2);

    const lua::Promise promise(engine);
    engine.getSystem().setClipboard(text, [&engine, promise](haylen::platform::SystemAnswer answer) { SystemAnswerBinding::settle(engine, promise, answer); });
    promise.tie(L, 2, "system.writeClipboardAsync");
    promise.push(L);
    return 1;
}

// Returns a promise that resolves on a later frame with a list of `{name, license, text}`, in the order of the notices of the app.
int SystemBinding::licenses(lua_State* L) {
    lua::Promise::checkOptions(L, 1);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    // clang-format off
    engine.getSystem().readLicenses([promise](std::vector<haylen::platform::License> found, const std::optional<haylen::core::ContractError>& failure) {
        if (failure) {
            promise.reject({.code = std::string(haylen::core::ContractError::getResultName(failure->getResult())), .message = failure->what()});
            return;
        }

        promise.resolveWith([found = std::move(found)](lua_State* state) { pushLicenses(state, found); });
    });
    // clang-format on
    promise.tie(L, 1, "system.licensesAsync");
    promise.push(L);
    return 1;
}

void SystemBinding::pushLicenses(lua_State* L, const std::vector<haylen::platform::License>& licenses) {
    lua_createtable(L, static_cast<int>(licenses.size()), 0);
    for (std::size_t index = 0; index < licenses.size(); ++index) {
        const haylen::platform::License& license = licenses[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, license.name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, license.license);
        lua_setfield(L, -2, "license");
        lua::Stack::push(L, license.text);
        lua_setfield(L, -2, "text");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int SystemBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"info", &lua::Binding::native<&info>},
        {"theme", &lua::Binding::native<&theme>},
        {"battery", &lua::Binding::native<&battery>},
        {"powerSaving", &lua::Binding::native<&powerSaving>},
        {"thermalState", &lua::Binding::native<&thermalState>},
        {"timeZone", &lua::Binding::native<&timeZone>},
        {"languages", &lua::Binding::native<&languages>},
        {"readClipboardAsync", &lua::Binding::native<&clipboard>},
        {"writeClipboardAsync", &lua::Binding::native<&setClipboard>},
        {"licensesAsync", &lua::Binding::native<&licenses>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void SystemBinding::install(lua_State* L) {
    lua::core::EventsBinding::addPayload<haylen::platform::System::SystemLanguagesChanged>(&pushLanguagesChanged);
    lua::Binding::preload(L, "haylen.system", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::platform
