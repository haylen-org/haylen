// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5c858591be1e5198e759b79d3840a21c6e47ccafa2642deedfba66eae236c2d4`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/xr/ScriptedSessionProvider.hpp"
#include "haylen/lua/xr/ScriptedTrackingProvider.hpp"
#include "haylen/xr/ExtensionClient.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::lua::xr {

// The client of the interface `haylen.xr.Extension` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. An extension of the sessions of XR, which a plugin adds to `Extensions` for a feature that a runtime offers behind a permission or an extension of its API, such as the joints of the hands, the planes and the meshes of the world, persistent anchors, the gaze, the face or the body. Before a runtime opens a session, the engine asks every extension for the features of that runtime that it needs, and adds them to the request, so a runtime of OpenXR enables the extensions of its API and a browser asks for the features of WebXR. Once the session opened, the extension reaches the system through the handles of `Session.getNative`, reads what it tracks in every frame and publishes it through the `Tracking` that it received, which the app reads as the hands, planes, meshes and anchors of the session. The plugin owns the permission of the feature and asks for it through the permission contract before the app opens the session.
class ExtensionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.xr.Extension";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"getName", &getName},
            {"listFeatures", &listFeatures},
            {"start", &start},
            {"update", &update},
            {"stop", &stop},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::ExtensionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getName();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int listFeatures(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::ExtensionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto runtime = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto mode = haylen::lua::Stack::read<haylen::xr::RuntimeClient::Mode>(L, 3);
            const auto features = haylen::lua::ContractValues::readSink(L, 4, &pushCXrExtensionFeature, storage);
            client.listFeatures(runtime, mode, features);
            return 0;
        });
        // clang-format on
    }

    static int start(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::ExtensionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto session = readXrSessionObject(L, 2, storage);
            const auto tracking = readXrTrackingObject(L, 3, storage);
            client.start(session, tracking);
            return 0;
        });
        // clang-format on
    }

    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::ExtensionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto session = readXrSessionObject(L, 2, storage);
            const auto frame = readXrSessionFrame(L, 3);
            client.update(session, frame);
            return 0;
        });
        // clang-format on
    }

    static int stop(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::ExtensionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto session = readXrSessionObject(L, 2, storage);
            client.stop(session);
            return 0;
        });
        // clang-format on
    }

    static void pushCXrExtensionFeature(lua_State* L, const void* value) {
        pushXrExtensionFeature(L, haylen::core::ContractStruct::read<haylen::xr::ExtensionClient::Feature>(value));
    }

    static void pushXrExtensionFeature(lua_State* L, const haylen::xr::ExtensionClient::Feature& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.required);
        lua_setfield(L, -2, "required");
    }

    [[nodiscard]] static haylen::xr::SessionClient::Frame readXrSessionFrame(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Frame result;
        haylen::lua::ContractValues::readField(L, table, "displayTime", [&] { result.displayTime = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "shouldRender", [&] { result.shouldRender = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "viewCount", [&] { result.viewCount = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient readXrSessionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.xr.Session", object)) {
            return haylen::xr::SessionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::xr::ScriptedSessionProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.xr.Session", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::xr::SessionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.xr.Session");
        return haylen::xr::SessionClient();
    }

    [[nodiscard]] static haylen::xr::TrackingClient readXrTrackingObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.xr.Tracking", object)) {
            return haylen::xr::TrackingClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::xr::ScriptedTrackingProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.xr.Tracking", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::xr::TrackingClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.xr.Tracking");
        return haylen::xr::TrackingClient();
    }
};

} // namespace haylen::lua::xr
