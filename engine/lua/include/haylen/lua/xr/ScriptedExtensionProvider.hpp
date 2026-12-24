// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `278c2a77a645dbb20e0fdce7780e6bc912a1d744d4e5e75972f355d7172b6237`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/xr/ExtensionClient.hpp"
#include "haylen/xr/ExtensionProvider.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::lua::xr {

// The provider of the interface `haylen.xr.Extension` that a Lua table gives, calling the method of the table with the name of each function. An extension of the sessions of XR, which a plugin adds to `Extensions` for a feature that a runtime offers behind a permission or an extension of its API, such as the joints of the hands, the planes and the meshes of the world, persistent anchors, the gaze, the face or the body. Before a runtime opens a session, the engine asks every extension for the features of that runtime that it needs, and adds them to the request, so a runtime of OpenXR enables the extensions of its API and a browser asks for the features of WebXR. Once the session opened, the extension reaches the system through the handles of `Session.getNative`, reads what it tracks in every frame and publishes it through the `Tracking` that it received, which the app reads as the hands, planes, meshes and anchors of the session. The plugin owns the permission of the feature and asks for it through the permission contract before the app opens the session.
class ScriptedExtensionProvider final : public haylen::xr::ExtensionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedExtensionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.xr.Extension";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getName", "listFeatures"});
    }

    [[nodiscard]] std::string_view getName() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getName", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void listFeatures(std::string_view runtime, haylen::xr::RuntimeClient::Mode mode, HaylenSink features) noexcept override {
        haylen::lua::ContractValues::Lent lent;
        try {
            // clang-format off
            runMethod("listFeatures", [&](lua_State* L) {
                haylen::lua::Stack::push(L, runtime);
                haylen::lua::Stack::push(L, mode);
                haylen::lua::ContractValues::pushSink(L, features, &writeXrExtensionFeature, lent);
                callMethod(L, 3, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void start(haylen::xr::SessionClient session, haylen::xr::TrackingClient tracking) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        const bool given = tryMethod("start", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, session.getObject(), "haylen.xr.Session", &lent);
            haylen::lua::ContractValues::pushObject(L, tracking.getObject(), "haylen.xr.Tracking", &lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
        if (!given) {
            haylen::xr::ExtensionProvider::start(session, tracking);
        }
    }

    void update(haylen::xr::SessionClient session, const haylen::xr::SessionClient::Frame& frame) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        const bool given = tryMethod("update", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, session.getObject(), "haylen.xr.Session", &lent);
            pushXrSessionFrame(L, frame);
            callMethod(L, 2, 0);
        });
        // clang-format on
        if (!given) {
            haylen::xr::ExtensionProvider::update(session, frame);
        }
    }

    void stop(haylen::xr::SessionClient session) noexcept override {
        haylen::lua::ContractValues::Lent lent;
        try {
            // clang-format off
            const bool given = tryMethod("stop", [&](lua_State* L) {
                haylen::lua::ContractValues::pushObject(L, session.getObject(), "haylen.xr.Session", &lent);
                callMethod(L, 1, 0);
            });
            // clang-format on
            if (!given) {
                haylen::xr::ExtensionProvider::stop(session);
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    static void pushXrSessionFrame(lua_State* L, const haylen::xr::SessionClient::Frame& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.displayTime);
        lua_setfield(L, -2, "displayTime");
        haylen::lua::Stack::push(L, value.shouldRender);
        lua_setfield(L, -2, "shouldRender");
        haylen::lua::Stack::push(L, value.viewCount);
        lua_setfield(L, -2, "viewCount");
    }

    [[nodiscard]] static haylen::xr::ExtensionClient::Feature readXrExtensionFeature(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::ExtensionClient::Feature result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "required", [&] { result.required = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    static void writeXrExtensionFeature(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::xr::ExtensionClient::Feature value = readXrExtensionFeature(L, index, storage);
        const HaylenXrExtensionFeature converted = haylen::xr::ExtensionClient::Feature::toC(value);
        sink.write(sink.user, &converted);
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::xr
