#include "platform/BridgeBinding.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Bytes.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "platform/StreamsBinding.hpp"
#include "runtime/Owners.hpp"
#include "varn/dataview/DataViewJson.h"

namespace haylen::lua::platform {

// A payload that Lua leaves out is an empty object, strings marked with `bridge.bytes` become byte buffers and data views become their tokens.
haylen::platform::Bridge::Payload BridgeBinding::readPayload(lua_State* L, int index) {
    haylen::platform::Bridge::Payload payload;
    payload.json = lua_isnoneornil(L, index) ? haylen::core::Json::object() : lua::JsonConverter::readBridged(L, index, payload.buffers);
    payload.views = varn::dataview::DataViewJson::acquire(payload.json);
    return payload;
}

void BridgeBinding::pushPayload(lua_State* L, const haylen::platform::Bridge::Payload& payload) {
    lua::JsonConverter::pushBridged(L, payload.json, payload.buffers);
}

std::optional<std::chrono::steady_clock::duration> BridgeBinding::readTimeout(const lua::Options& fields, std::string_view what) {
    std::optional<double> seconds;
    fields.read("timeout", seconds);
    if (!seconds) {
        return std::nullopt;
    }

    return haylen::platform::Bridge::makeTimeout(*seconds, what);
}

// The call settles on the frame thread, and once it settled the end of its owner or its cancellation gives up nothing. It ties to its owner and its cancellation before it starts, so a wrong option leaves no call of the platform running and a cancellation that was cancelled already starts none.
void BridgeBinding::pushCall(lua_State* L, int optionsIndex, const std::function<std::uint64_t(haylen::platform::Bridge::Callback)>& start, std::function<void(std::uint64_t)> giveUp) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    auto id = std::make_shared<std::uint64_t>(0);
    // clang-format off
    auto call = std::make_shared<lua::Cancellation::Call>([giveUp = std::move(giveUp), id] {
        if (*id != 0) {
            giveUp(*id);
        }
    });
    // clang-format on
    lua::Cancellation::tie(L, optionsIndex, call);
    if (!call->isConnected()) {
        promise.rejectHandled(haylen::core::Failure{.code = std::string(haylen::core::Failure::kCancelled), .message = "The call was cancelled before it started."});
        promise.push(L);
        return;
    }

    // clang-format off
    *id = start([promise, call](haylen::platform::Bridge::Result result) {
        call->finish();
        promise.settle(checkDepth(std::move(result)), &pushPayload);
    });
    // clang-format on
    promise.push(L);
}

// An answer that nests deeper than Lua takes would fail while the awaiting coroutines resume and leave them waiting forever, so it fails the call.
haylen::platform::Bridge::Result BridgeBinding::checkDepth(haylen::platform::Bridge::Result result) {
    if (!result.isOk()) {
        return result;
    }

    try {
        lua::JsonConverter::validate(result.getValue().json);
    } catch (const std::invalid_argument& error) {
        return haylen::core::Failure{.code = "invalidJson", .message = error.what()};
    }

    return result;
}

void BridgeBinding::pushMethodCall(lua_State* L, const std::string& method, int payloadIndex, int optionsIndex) {
    pushPayloadCall(L, method, readPayload(L, payloadIndex), optionsIndex);
}

void BridgeBinding::pushViewCall(lua_State* L, const std::string& method, std::uint64_t view, int payloadIndex, int optionsIndex) {
    haylen::platform::Bridge::Payload payload = readPayload(L, payloadIndex);
    if (!payload.json.is_object()) {
        throw std::invalid_argument("The parameters of a call of a native view are a table, such as {zoom = 12}.");
    }

    if (payload.json.contains("view")) {
        throw std::invalid_argument("The parameters of a call of a native view hold no \"view\", since the call names the view itself.");
    }

    payload.json["view"] = view;
    pushPayloadCall(L, method, payload, optionsIndex);
}

void BridgeBinding::pushPayloadCall(lua_State* L, const std::string& method, const haylen::platform::Bridge::Payload& payload, int optionsIndex) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    std::optional<std::chrono::steady_clock::duration> timeout;
    if (!lua_isnoneornil(L, optionsIndex)) {
        luaL_checktype(L, optionsIndex, LUA_TTABLE);
        const lua::Options fields(L, optionsIndex, {kCallOptions});
        timeout = readTimeout(fields, "a bridge call");
    }

    // clang-format off
    pushCall(L, optionsIndex, [&](haylen::platform::Bridge::Callback settle) {
        return engine.getPlatform().call(method, payload, std::move(settle), timeout);
    }, [&engine](std::uint64_t id) {
        static_cast<void>(engine.getPlatform().cancel(id));
    });
    // clang-format on
}

// A listener without an owner belongs to the default owner, so a module that listens at its top level stops listening when it reloads.
void BridgeBinding::pushConnection(lua_State* L, const std::string& event, int listenerIndex) {
    luaL_checktype(L, listenerIndex, LUA_TFUNCTION);
    const int optionsIndex = listenerIndex + 1;
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, optionsIndex, {kListenerOptions}));

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    auto function = std::make_shared<lua::Owners::Function>(L, listenerIndex, owner);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = lua::Runtime::getEngine(L).getPlatform().on(event, [function, main](const haylen::platform::Bridge::Payload& payload) {
        lua::Runtime::runReporting(main, [&] {
            if (function->push(main)) {
                pushPayload(main, payload);
                lua::Runtime::protectedCall(main, 1, 0);
            }
        });
    }, lifetime);
    // clang-format on
    lua::Owners::pushConnection(L, owner, std::move(connection));
}

// Calls a native method with `callAsync(method, payload, {owner, cancel, timeout})` and returns the promise of its result.
int BridgeBinding::callAsync(lua_State* L) {
    pushMethodCall(L, lua::Stack::read<std::string>(L, 1), 2, 3);
    return 1;
}

// Calls a method with `send(method, payload)` when nothing needs its answer, which makes no promise and drops the answer.
int BridgeBinding::send(lua_State* L) {
    const std::string method = lua::Stack::read<std::string>(L, 1);
    lua::Runtime::getEngine(L).getPlatform().send(method, readPayload(L, 2));
    return 0;
}

// Listens to native events with `on(name, function(payload), {owner})` and returns a connection with a `disconnect` method.
int BridgeBinding::on(lua_State* L) {
    pushConnection(L, lua::Stack::read<std::string>(L, 1), 2);
    return 1;
}

// Marks a string with `bytes(data)` to cross the bridge as a byte buffer, since plain strings cross as text.
int BridgeBinding::bytes(lua_State* L) {
    const std::string_view data = lua::Stack::read<std::string_view>(L, 1);
    const auto* first = reinterpret_cast<const std::byte*>(data.data());
    lua::Userdata::emplace<lua::Bytes>(L, lua::Bytes{.data = {first, first + data.size()}});
    return 1;
}

int BridgeBinding::getBytesSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<lua::Bytes>(L, 1).data.size());
    return 1;
}

// Lists the plugins of `haylen.json` as tables with `id`, `version` and `native`.
int BridgeBinding::plugins(lua_State* L) {
    const std::vector<haylen::platform::NativePlugin> all = lua::Runtime::getEngine(L).getNativePlugins();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, all[index].id);
        lua_setfield(L, -2, "id");
        lua::Stack::push(L, all[index].version);
        lua_setfield(L, -2, "version");
        lua::Stack::push(L, all[index].native);
        lua_setfield(L, -2, "native");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns the handle of a plugin of `haylen.json` with `plugin(id)`, which the Lua modules of the plugin use to reach its native part.
int BridgeBinding::plugin(lua_State* L) {
    const std::string id = lua::Stack::read<std::string>(L, 1);
    for (haylen::platform::NativePlugin& found : lua::Runtime::getEngine(L).getNativePlugins()) {
        if (found.id == id) {
            lua::Userdata::emplace<haylen::platform::NativePlugin>(L, std::move(found));
            return 1;
        }
    }

    throw std::invalid_argument("The plugin \"" + id + "\" is not among the plugins of \"haylen.json\".");
}

int BridgeBinding::screenShowing(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getScreens().isShowing());
    return 1;
}

int BridgeBinding::getPluginId(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::NativePlugin>(L, 1).id);
    return 1;
}

int BridgeBinding::getPluginVersion(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::NativePlugin>(L, 1).version);
    return 1;
}

// The values of `haylen.json` over the defaults of `plugin.json`.
int BridgeBinding::getPluginParameters(lua_State* L) {
    lua::JsonConverter::push(L, lua::Userdata::check<haylen::platform::NativePlugin>(L, 1).parameters);
    return 1;
}

// The settings that `haylen.json` gives the plugin.
int BridgeBinding::getPluginSettings(lua_State* L) {
    lua::JsonConverter::push(L, lua::Userdata::check<haylen::platform::NativePlugin>(L, 1).settings);
    return 1;
}

// The platform may load the native part of the plugin after the handle was made, so the handle asks every time.
int BridgeBinding::isPluginNative(lua_State* L) {
    const std::vector<std::string> loaded = lua::Runtime::getEngine(L).getNativeParts();
    lua::Stack::push(L, std::ranges::binary_search(loaded, lua::Userdata::check<haylen::platform::NativePlugin>(L, 1).id));
    return 1;
}

// Plugins name their methods and events after their id, so the handle puts the id in front of the name that its method receives.
std::string BridgeBinding::getPluginName(lua_State* L) {
    const std::string& id = lua::Userdata::check<haylen::platform::NativePlugin>(L, 1).id;
    const std::string name = lua::Stack::read<std::string>(L, 2);
    if (name.empty()) {
        throw std::invalid_argument("A method or event of the plugin \"" + id + "\" needs a name.");
    }

    return id + "." + name;
}

int BridgeBinding::callPluginAsync(lua_State* L) {
    pushMethodCall(L, getPluginName(L), 3, 4);
    return 1;
}

int BridgeBinding::sendToPlugin(lua_State* L) {
    const std::string method = getPluginName(L);
    lua::Runtime::getEngine(L).getPlatform().send(method, readPayload(L, 3));
    return 0;
}

int BridgeBinding::onPlugin(lua_State* L) {
    pushConnection(L, getPluginName(L), 3);
    return 1;
}

// Returns the video stream `name` of the plugin with `handle:videoStream(name)`, or `nil` while its native part has not opened it.
int BridgeBinding::videoStreamOfPlugin(lua_State* L) {
    StreamsBinding::pushVideoStream(L, lua::Userdata::check<haylen::platform::NativePlugin>(L, 1).id, lua::Stack::read<std::string>(L, 2));
    return 1;
}

int BridgeBinding::audioStreamOfPlugin(lua_State* L) {
    StreamsBinding::pushAudioStream(L, lua::Userdata::check<haylen::platform::NativePlugin>(L, 1).id, lua::Stack::read<std::string>(L, 2));
    return 1;
}

// Opens a screen of the plugin with `handle:openScreenAsync(name, input, {state, opaque, owner, cancel, timeout})` and returns the promise of its result.
int BridgeBinding::openScreenOfPluginAsync(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    std::string id = lua::Userdata::check<haylen::platform::NativePlugin>(L, 1).id;
    std::string screen = lua::Stack::read<std::string>(L, 2);
    if (screen.empty()) {
        throw std::invalid_argument("A screen of the plugin \"" + id + "\" needs a name.");
    }

    haylen::platform::Bridge::Payload input = readPayload(L, 3);
    haylen::platform::Screens::Options options = readScreenOptions(L, 4);

    // clang-format off
    pushCall(L, 4, [&](haylen::platform::Bridge::Callback settle) {
        return engine.getScreens().open(std::move(id), std::move(screen), std::move(input), std::move(options), std::move(settle));
    }, [&engine](std::uint64_t screenId) {
        static_cast<void>(engine.getScreens().cancel(screenId));
    });
    // clang-format on
    return 1;
}

// The state goes where the platform keeps it across the end of the process, such as the session storage of a page, which holds text, so it takes no bytes.
haylen::platform::Screens::Options BridgeBinding::readScreenOptions(lua_State* L, int index) {
    haylen::platform::Screens::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kScreenOptions});
    fields.read("opaque", options.opaque);
    options.timeout = readTimeout(fields, "a screen");

    lua_getfield(L, index, "state");
    std::vector<std::vector<std::byte>> buffers;
    options.state = lua_isnil(L, -1) ? haylen::core::Json(nullptr) : lua::JsonConverter::read(L, -1, buffers);
    lua_pop(L, 1);

    if (!buffers.empty()) {
        throw std::invalid_argument("The state of a screen is JSON without bytes.");
    }

    return options;
}

int BridgeBinding::open(lua_State* L) {
    lua::ClassBuilder<haylen::platform::NativePlugin>(L).property("id", &lua::Binding::native<&getPluginId>).property("version", &lua::Binding::native<&getPluginVersion>).property("parameters", &lua::Binding::native<&getPluginParameters>).property("settings", &lua::Binding::native<&getPluginSettings>).property("native", &lua::Binding::native<&isPluginNative>).function("callAsync", &lua::Binding::native<&callPluginAsync>).function("send", &lua::Binding::native<&sendToPlugin>).function("on", &lua::Binding::native<&onPlugin>).function("videoStream", &lua::Binding::native<&videoStreamOfPlugin>).function("audioStream", &lua::Binding::native<&audioStreamOfPlugin>).function("openScreenAsync", &lua::Binding::native<&openScreenOfPluginAsync>).install();

    const auto functions = std::to_array<luaL_Reg>({
        {"callAsync", &lua::Binding::native<&callAsync>},
        {"send", &lua::Binding::native<&send>},
        {"on", &lua::Binding::native<&on>},
        {"bytes", &lua::Binding::native<&bytes>},
        {"plugins", &lua::Binding::native<&plugins>},
        {"plugin", &lua::Binding::native<&plugin>},
        {"screenShowing", &lua::Binding::native<&screenShowing>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

// The bytes that a module of a plugin marks exist before any module is required, so every module finds their class.
void BridgeBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::Bytes>(L).property("size", &lua::Binding::native<&getBytesSize>).install();
    StreamsBinding::install(L);
    lua::Binding::preload(L, "haylen.bridge", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::platform
