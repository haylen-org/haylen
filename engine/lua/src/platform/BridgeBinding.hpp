#pragma once

#include <lua.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/Screens.hpp"
#include "haylen/platform/plugins/NativePlugin.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::lua::platform {

// Installs `haylen.bridge`, which calls the methods of the native parts of plugins, hears their events and hands the Lua modules of plugins the handles of their plugins.
class BridgeBinding final {
  public:
    static void install(lua_State* L);

    // Calls a method of the plugin of a native view with the parameters and options at the given stack indexes, which the call joins the number of the view to as `view`, and pushes the promise of its result.
    static void pushViewCall(lua_State* L, const std::string& method, std::uint64_t view, int payloadIndex, int optionsIndex);

  private:
    static constexpr std::array<std::string_view, 3> kCallOptions{"owner", "cancel", "timeout"};
    static constexpr std::array<std::string_view, 1> kListenerOptions{"owner"};
    static constexpr std::array<std::string_view, 5> kScreenOptions{"state", "opaque", "owner", "cancel", "timeout"};

    // Reads the Lua value at `index` as the JSON of a payload, with the byte buffers of the strings that `bridge.bytes` marked.
    [[nodiscard]] static haylen::platform::Bridge::Payload readPayload(lua_State* L, int index);

    // Pushes the JSON of a payload, with a Lua string in the place of every buffer it refers to.
    static void pushPayload(lua_State* L, const haylen::platform::Bridge::Payload& payload);

    // Reads the option `timeout` of the options table at index as a positive number of seconds, or nothing without one.
    [[nodiscard]] static std::optional<std::chrono::steady_clock::duration> readTimeout(const lua::Options& fields, std::string_view what);

    // Starts the call that `start` makes with the callback that settles its promise, ties it to the `owner` and the `cancel` of the options at the given index, and pushes its promise. The call gives up through `giveUp` with the id that `start` returned.
    static void pushCall(lua_State* L, int optionsIndex, const std::function<std::uint64_t(haylen::platform::Bridge::Callback)>& start, std::function<void(std::uint64_t)> giveUp);

    // Calls the method with the payload and options at the given stack indexes and pushes the promise of its result.
    static void pushMethodCall(lua_State* L, const std::string& method, int payloadIndex, int optionsIndex);
    static void pushPayloadCall(lua_State* L, const std::string& method, const haylen::platform::Bridge::Payload& payload, int optionsIndex);

    // Rejects the promise with the failure of a call: a table with the message in `error`, the `code` and the `data` that native code sent. A cancelled call never stops the app.
    static void reject(haylen::core::Engine& engine, const lua::Promise& promise, const haylen::platform::Bridge::Error& error);

    // Connects the listener at the given stack index to the native event, with the owner of the options at the next index or the default owner, and pushes the connection.
    static void pushConnection(lua_State* L, const std::string& event, int listenerIndex);

    // Reads the options of `openScreenAsync` at the given stack index: the state as JSON without bytes, whether the screen is opaque and its timeout.
    [[nodiscard]] static haylen::platform::Screens::Options readScreenOptions(lua_State* L, int index);

    static int callAsync(lua_State* L);
    static int send(lua_State* L);
    static int on(lua_State* L);
    static int bytes(lua_State* L);
    static int getBytesSize(lua_State* L);
    static int plugins(lua_State* L);
    static int plugin(lua_State* L);
    static int screenShowing(lua_State* L);
    static int getPluginId(lua_State* L);
    static int getPluginVersion(lua_State* L);
    static int getPluginParameters(lua_State* L);
    static int isPluginNative(lua_State* L);
    [[nodiscard]] static std::string getPluginName(lua_State* L);
    static int callPluginAsync(lua_State* L);
    static int sendToPlugin(lua_State* L);
    static int onPlugin(lua_State* L);
    static int videoStreamOfPlugin(lua_State* L);
    static int audioStreamOfPlugin(lua_State* L);
    static int openScreenOfPluginAsync(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::platform

namespace haylen::lua {

template <> struct Type<haylen::platform::NativePlugin> {
    static constexpr const char* kName = "haylen.NativePlugin";
    using Storage = haylen::platform::NativePlugin;
};

} // namespace haylen::lua
