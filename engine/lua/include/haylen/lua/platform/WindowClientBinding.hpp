// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `427f7abaa075ca627412eb9f713cc0ea7d5a31c97f1170da12a36b4a90d9ef8f`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/WindowClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Window` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The window that the app draws into, as the platform shows it: the surface that the GPU device of each graphics API draws into, the size and scale of its framebuffer, fullscreen, the title, the cursor, the mode of the mouse, closing, whether an app may end itself, the splash screen, the halts of the debugger, focus, the screen saver, the frame rate and the pixel density cap. The engine keeps everything else of the window, such as the style it asked for, the orientation and the share of the text input. The runtime of every platform that shows an app provides it.
class WindowClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Window";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 29> methods{{
            {"openFor", &openFor}, {"getApi", &getApi}, {"hasArea", &hasArea}, {"getSurface", &getSurface}, {"isContextLost", &isContextLost}, {"renewContext", &renewContext}, {"closeSurface", &closeSurface}, {"getFramebufferSize", &getFramebufferSize}, {"getPixelDensity", &getPixelDensity}, {"isFullscreen", &isFullscreen}, {"enterFullscreen", &enterFullscreen}, {"leaveFullscreen", &leaveFullscreen}, {"setTitle", &setTitle}, {"setCursor", &setCursor}, {"setMouseMode", &setMouseMode}, {"canBeTransparent", &canBeTransparent}, {"isTakingFrames", &isTakingFrames}, {"requestClose", &requestClose}, {"close", &close}, {"canQuit", &canQuit}, {"endSplashScreen", &endSplashScreen}, {"pumpHaltedEvents", &pumpHaltedEvents}, {"setFocusable", &setFocusable}, {"suspendScreenSaver", &suspendScreenSaver}, {"resumeScreenSaver", &resumeScreenSaver}, {"setFrameRate", &setFrameRate}, {"setVsync", &setVsync}, {"setMaxPixelDensity", &setMaxPixelDensity}, {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int openFor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto api = haylen::lua::Stack::read<haylen::gpu::Api>(L, 2);
            client.openFor(api);
            return 0;
        });
        // clang-format on
    }

    static int getApi(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getApi();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int hasArea(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.hasArea();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getSurface(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getSurface();
            pushPlatformGpuSurface(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isContextLost(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isContextLost();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int renewContext(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.renewContext();
            return 0;
        });
        // clang-format on
    }

    static int closeSurface(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.closeSurface();
            return 0;
        });
        // clang-format on
    }

    static int getFramebufferSize(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFramebufferSize();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getPixelDensity(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getPixelDensity();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isFullscreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isFullscreen();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int enterFullscreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto target = readPlatformWindowFullscreenTarget(L, 2, storage);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformAnswer, storage);
            storage.handCallbacks();
            client.enterFullscreen(target, answer);
            return 0;
        });
        // clang-format on
    }

    static int leaveFullscreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto answer = haylen::lua::ContractValues::readCallback(L, 2, &pushCPlatformAnswer, storage);
            storage.handCallbacks();
            client.leaveFullscreen(answer);
            return 0;
        });
        // clang-format on
    }

    static int setTitle(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.setTitle(value);
            return 0;
        });
        // clang-format on
    }

    static int setCursor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<haylen::platform::WindowClient::Cursor>(L, 2);
            client.setCursor(value);
            return 0;
        });
        // clang-format on
    }

    static int setMouseMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto mode = haylen::lua::Stack::read<haylen::platform::WindowClient::MouseMode>(L, 2);
            const auto options = readPlatformWindowMouseModeOptions(L, 3);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 4, &pushCPlatformAnswer, storage);
            storage.handCallbacks();
            client.setMouseMode(mode, options, answer);
            return 0;
        });
        // clang-format on
    }

    static int canBeTransparent(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.canBeTransparent();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isTakingFrames(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isTakingFrames();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int requestClose(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.requestClose();
            return 0;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.close();
            return 0;
        });
        // clang-format on
    }

    static int canQuit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.canQuit();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int endSplashScreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto fadeOutSeconds = haylen::lua::Stack::read<float>(L, 2);
            client.endSplashScreen(fadeOutSeconds);
            return 0;
        });
        // clang-format on
    }

    static int pumpHaltedEvents(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.pumpHaltedEvents();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setFocusable(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<bool>(L, 2);
            client.setFocusable(value);
            return 0;
        });
        // clang-format on
    }

    static int suspendScreenSaver(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto answer = haylen::lua::ContractValues::readCallback(L, 2, &pushCPlatformAnswer, storage);
            storage.handCallbacks();
            client.suspendScreenSaver(answer);
            return 0;
        });
        // clang-format on
    }

    static int resumeScreenSaver(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto answer = haylen::lua::ContractValues::readCallback(L, 2, &pushCPlatformAnswer, storage);
            storage.handCallbacks();
            client.resumeScreenSaver(answer);
            return 0;
        });
        // clang-format on
    }

    static int setFrameRate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto framesPerSecond = haylen::lua::Stack::read<std::int32_t>(L, 2);
            client.setFrameRate(framesPerSecond);
            return 0;
        });
        // clang-format on
    }

    static int setVsync(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<bool>(L, 2);
            client.setVsync(value);
            return 0;
        });
        // clang-format on
    }

    static int setMaxPixelDensity(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto cap = haylen::lua::Stack::read<float>(L, 2);
            client.setMaxPixelDensity(cap);
            return 0;
        });
        // clang-format on
    }

    static void pushCPlatformAnswer(lua_State* L, const void* value) {
        pushPlatformAnswer(L, haylen::core::ContractStruct::read<haylen::platform::Answer>(value));
    }

    static void pushPlatformAnswer(lua_State* L, const haylen::platform::Answer& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        pushPlatformAnswerRequirementList(L, value.missing);
        lua_setfield(L, -2, "missing");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushPlatformAnswerRequirement(lua_State* L, const haylen::platform::AnswerRequirement& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.file);
        lua_setfield(L, -2, "file");
        haylen::lua::Stack::push(L, value.snippet);
        lua_setfield(L, -2, "snippet");
    }

    static void pushPlatformAnswerRequirementList(lua_State* L, std::span<const HaylenPlatformAnswerRequirement> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformAnswerRequirement(L, haylen::platform::AnswerRequirement::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformGpuSurface(lua_State* L, const haylen::platform::GpuSurface& value) {
        lua_createtable(L, 0, 18);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.layer);
        lua_setfield(L, -2, "layer");
        haylen::lua::Stack::push(L, value.window);
        lua_setfield(L, -2, "window");
        haylen::lua::Stack::push(L, value.display);
        lua_setfield(L, -2, "display");
        haylen::lua::Stack::push(L, value.canvas);
        lua_setfield(L, -2, "canvas");
        haylen::lua::Stack::push(L, value.gl);
        lua_setfield(L, -2, "gl");
        haylen::lua::Stack::push(L, value.transactions);
        lua_setfield(L, -2, "transactions");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.windowWidth);
        lua_setfield(L, -2, "windowWidth");
        haylen::lua::Stack::push(L, value.windowHeight);
        lua_setfield(L, -2, "windowHeight");
        haylen::lua::Stack::push(L, value.sampleCount);
        lua_setfield(L, -2, "sampleCount");
        haylen::lua::Stack::push(L, value.vsync);
        lua_setfield(L, -2, "vsync");
        haylen::lua::Stack::push(L, value.transparent);
        lua_setfield(L, -2, "transparent");
        haylen::lua::Stack::push(L, value.detached);
        lua_setfield(L, -2, "detached");
        haylen::lua::Stack::push(L, value.pacingVm);
        lua_setfield(L, -2, "pacingVm");
        haylen::lua::Stack::push(L, value.pacingActivity);
        lua_setfield(L, -2, "pacingActivity");
        haylen::lua::Stack::push(L, value.refreshNanoseconds);
        lua_setfield(L, -2, "refreshNanoseconds");
    }

    [[nodiscard]] static haylen::platform::WindowClient::FullscreenTarget readPlatformWindowFullscreenTarget(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::WindowClient::FullscreenTarget result;
        haylen::lua::ContractValues::readField(L, table, "display", [&] { result.display = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "exclusive", [&] { result.exclusive = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "refreshRate", [&] { result.refreshRate = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pixelDensity", [&] { result.pixelDensity = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::platform::WindowClient::MouseModeOptions readPlatformWindowMouseModeOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::WindowClient::MouseModeOptions result;
        haylen::lua::ContractValues::readField(L, table, "raw", [&] { result.raw = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::platform
