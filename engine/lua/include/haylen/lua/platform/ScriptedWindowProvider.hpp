// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `917bb9a5c0f1d5e833d79c17d31f83da76291c3108db0bc4d6c591886a3cd145`.
#pragma once

#include <array>
#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/SurfaceKind.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/AnswerState.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "haylen/platform/WindowProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Window` that a Lua table gives, calling the method of the table with the name of each function. The window that the app draws into, as the platform shows it: the surface that the GPU device of each graphics API draws into, the size and scale of its framebuffer, fullscreen, the title, the cursor, the mode of the mouse, closing, whether an app may end itself, the splash screen, the halts of the debugger, focus, the screen saver, the frame rate and the pixel density cap. The engine keeps everything else of the window, such as the style it asked for, the orientation and the share of the text input. The runtime of every platform that shows an app provides it.
class ScriptedWindowProvider final : public haylen::platform::WindowProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWindowProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Window";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"openFor", "getApi", "hasArea", "getSurface", "isContextLost", "renewContext", "closeSurface", "getFramebufferSize", "getPixelDensity", "isFullscreen", "enterFullscreen", "leaveFullscreen", "setTitle", "setCursor", "setMouseMode", "canBeTransparent", "isTakingFrames", "requestClose", "close", "canQuit", "endSplashScreen", "pumpHaltedEvents", "setFocusable", "suspendScreenSaver", "resumeScreenSaver", "setFrameRate", "setVsync", "setMaxPixelDensity"});
    }

    void openFor(haylen::gpu::Api api) override {
        // clang-format off
        runMethod("openFor", [&](lua_State* L) {
            haylen::lua::Stack::push(L, api);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::gpu::Api getApi() noexcept override {
        haylen::gpu::Api result{};
        try {
            // clang-format off
            runMethod("getApi", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::gpu::Api>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool hasArea() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("hasArea", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::platform::GpuSurface getSurface() override {
        results.clear();
        haylen::platform::GpuSurface result{};
        // clang-format off
        runMethod("getSurface", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readPlatformGpuSurface(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool isContextLost() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isContextLost", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void renewContext() override {
        // clang-format off
        runMethod("renewContext", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void closeSurface() noexcept override {
        try {
            // clang-format off
            runMethod("closeSurface", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] haylen::math::Vec2 getFramebufferSize() noexcept override {
        haylen::math::Vec2 result{};
        try {
            // clang-format off
            runMethod("getFramebufferSize", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] float getPixelDensity() noexcept override {
        float result{};
        try {
            // clang-format off
            runMethod("getPixelDensity", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<float>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool isFullscreen() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isFullscreen", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void enterFullscreen(const haylen::platform::WindowClient::FullscreenTarget& target, HaylenCallback answer) override {
        // clang-format off
        runMethod("enterFullscreen", [&](lua_State* L) {
            pushPlatformWindowFullscreenTarget(L, target);
            haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformAnswer);
            callCompleting(L, "enterFullscreen", 2, kPlatformAnswerFailure);
        });
        // clang-format on
    }

    void leaveFullscreen(HaylenCallback answer) noexcept override {
        try {
            // clang-format off
            runMethod("leaveFullscreen", [&](lua_State* L) {
                haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformAnswer);
                callCompleting(L, "leaveFullscreen", 1, kPlatformAnswerFailure);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setTitle(std::string_view value) noexcept override {
        try {
            // clang-format off
            runMethod("setTitle", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setCursor(haylen::platform::WindowClient::Cursor value) noexcept override {
        try {
            // clang-format off
            runMethod("setCursor", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setMouseMode(haylen::platform::WindowClient::MouseMode mode, const haylen::platform::WindowClient::MouseModeOptions& options, HaylenCallback answer) override {
        // clang-format off
        runMethod("setMouseMode", [&](lua_State* L) {
            haylen::lua::Stack::push(L, mode);
            pushPlatformWindowMouseModeOptions(L, options);
            haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformAnswer);
            callCompleting(L, "setMouseMode", 3, kPlatformAnswerFailure);
        });
        // clang-format on
    }

    [[nodiscard]] bool canBeTransparent() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("canBeTransparent", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool isTakingFrames() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isTakingFrames", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void requestClose() noexcept override {
        try {
            // clang-format off
            runMethod("requestClose", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void close() noexcept override {
        try {
            // clang-format off
            runMethod("close", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] bool canQuit() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("canQuit", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void endSplashScreen(float fadeOutSeconds) noexcept override {
        try {
            // clang-format off
            runMethod("endSplashScreen", [&](lua_State* L) {
                haylen::lua::Stack::push(L, fadeOutSeconds);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] bool pumpHaltedEvents() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("pumpHaltedEvents", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setFocusable(bool value) noexcept override {
        try {
            // clang-format off
            runMethod("setFocusable", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void suspendScreenSaver(HaylenCallback answer) noexcept override {
        try {
            // clang-format off
            runMethod("suspendScreenSaver", [&](lua_State* L) {
                haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformAnswer);
                callCompleting(L, "suspendScreenSaver", 1, kPlatformAnswerFailure);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void resumeScreenSaver(HaylenCallback answer) noexcept override {
        try {
            // clang-format off
            runMethod("resumeScreenSaver", [&](lua_State* L) {
                haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformAnswer);
                callCompleting(L, "resumeScreenSaver", 1, kPlatformAnswerFailure);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setFrameRate(std::int32_t framesPerSecond) noexcept override {
        try {
            // clang-format off
            runMethod("setFrameRate", [&](lua_State* L) {
                haylen::lua::Stack::push(L, framesPerSecond);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setVsync(bool value) noexcept override {
        try {
            // clang-format off
            runMethod("setVsync", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setMaxPixelDensity(float cap) noexcept override {
        try {
            // clang-format off
            runMethod("setMaxPixelDensity", [&](lua_State* L) {
                haylen::lua::Stack::push(L, cap);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    static constexpr std::array<std::string_view, 2> kPlatformAnswerFailureStates{"denied", "unsupported"};
    static constexpr FailedAnswer kPlatformAnswerFailure{.holder = nullptr, .state = "state", .states = kPlatformAnswerFailureStates, .code = nullptr, .message = "message", .data = "missing"};

    static void callPlatformAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::Answer value = readPlatformAnswer(L, index, storage);
        const HaylenPlatformAnswer converted = haylen::platform::Answer::toC(value);
        callback.invoke(converted.header);
    }

    static void pushPlatformWindowFullscreenTarget(lua_State* L, const haylen::platform::WindowClient::FullscreenTarget& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.display);
        lua_setfield(L, -2, "display");
        haylen::lua::Stack::push(L, value.exclusive);
        lua_setfield(L, -2, "exclusive");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.refreshRate);
        lua_setfield(L, -2, "refreshRate");
        haylen::lua::Stack::push(L, value.pixelDensity);
        lua_setfield(L, -2, "pixelDensity");
    }

    static void pushPlatformWindowMouseModeOptions(lua_State* L, const haylen::platform::WindowClient::MouseModeOptions& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.raw);
        lua_setfield(L, -2, "raw");
    }

    [[nodiscard]] static haylen::platform::Answer readPlatformAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::Answer result;
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::platform::AnswerState>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "missing", [&] { result.missing = readPlatformAnswerRequirementList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::platform::AnswerRequirement readPlatformAnswerRequirement(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AnswerRequirement result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "file", [&] { result.file = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "snippet", [&] { result.snippet = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformAnswerRequirement> readPlatformAnswerRequirementList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformAnswerRequirement> items = storage.makeItems<HaylenPlatformAnswerRequirement>(count);
        const std::span<haylen::platform::AnswerRequirement> values = storage.makeItems<haylen::platform::AnswerRequirement>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readPlatformAnswerRequirement(L, -1, storage); });
            items[position] = haylen::platform::AnswerRequirement::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::GpuSurface readPlatformGpuSurface(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::GpuSurface result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::gpu::SurfaceKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "layer", [&] { result.layer = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "window", [&] { result.window = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "display", [&] { result.display = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "canvas", [&] { result.canvas = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "gl", [&] { result.gl = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "transactions", [&] { result.transactions = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "windowWidth", [&] { result.windowWidth = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "windowHeight", [&] { result.windowHeight = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "sampleCount", [&] { result.sampleCount = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "vsync", [&] { result.vsync = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "transparent", [&] { result.transparent = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "detached", [&] { result.detached = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pacingVm", [&] { result.pacingVm = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pacingActivity", [&] { result.pacingActivity = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "refreshNanoseconds", [&] { result.refreshNanoseconds = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
