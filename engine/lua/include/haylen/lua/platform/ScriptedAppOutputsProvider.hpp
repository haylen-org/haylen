// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `38d48564624ce8c7bf7a0e966f546dc26101ffca4261e947c3dc31c3f3b22eb9`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/AppOutputsClient.hpp"
#include "haylen/platform/AppOutputsProvider.hpp"
#include "haylen/platform/OutputsClient.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.AppOutputs` that a Lua table gives, calling the method of the table with the name of each function. The outputs that the app and its plugins open on displays other than the one of the window, such as a second screen, a projector or the display of a car. Whoever opens one draws into its render target, or mounts GUIs on it through `haylen.ui.Surfaces`, and the engine shows the target on the display at the end of every frame. The events `outputShown`, `outputResized`, `outputHidden` and `outputClosed` of the engine tell by the number of the output what happens to it.
class ScriptedAppOutputsProvider final : public haylen::platform::AppOutputsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedAppOutputsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.AppOutputs";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"open", "listOutputs", "describe", "getTarget", "close"});
    }

    [[nodiscard]] std::uint32_t open(std::string_view display, const haylen::platform::OutputsClient::Options& options, HaylenOwner owner) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            haylen::lua::Stack::push(L, display);
            pushPlatformOutputsOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void listOutputs(HaylenSink outputs) noexcept override {
        haylen::lua::ContractValues::Lent lent;
        try {
            // clang-format off
            runMethod("listOutputs", [&](lua_State* L) {
                haylen::lua::ContractValues::pushSink(L, outputs, &writePlatformAppOutputsDescription, lent);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] haylen::platform::AppOutputsClient::Description describe(std::uint32_t output) override {
        results.clear();
        haylen::platform::AppOutputsClient::Description result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            haylen::lua::Stack::push(L, output);
            callMethod(L, 1, 1);
            result = readPlatformAppOutputsDescription(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle getTarget(std::uint32_t output, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("getTarget", [&](lua_State* L) {
            haylen::lua::Stack::push(L, output);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void close(std::uint32_t output) override {
        // clang-format off
        runMethod("close", [&](lua_State* L) {
            haylen::lua::Stack::push(L, output);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushPlatformOutputsOptions(lua_State* L, const haylen::platform::OutputsClient::Options& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.fullscreen);
        lua_setfield(L, -2, "fullscreen");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.title);
        lua_setfield(L, -2, "title");
        haylen::lua::Stack::push(L, value.clearColor);
        lua_setfield(L, -2, "clearColor");
    }

    [[nodiscard]] static haylen::platform::AppOutputsClient::Description readPlatformAppOutputsDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AppOutputsClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "output", [&] { result.output = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::platform::AppOutputsClient::State>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "display", [&] { result.display = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "size", [&] { result.size = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pixelDensity", [&] { result.pixelDensity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "workArea", [&] { result.workArea = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        return result;
    }

    static void writePlatformAppOutputsDescription(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::AppOutputsClient::Description value = readPlatformAppOutputsDescription(L, index, storage);
        const HaylenPlatformAppOutputsDescription converted = haylen::platform::AppOutputsClient::Description::toC(value);
        sink.write(sink.user, &converted);
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
