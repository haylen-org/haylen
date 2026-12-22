// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e9eead61fa493a1795ed88c040b781bf2d322d752581063b464b2b1ee1e7f33a`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "haylen/xr/TrackingProvider.hpp"

namespace haylen::lua::xr {

// The provider of the interface `haylen.xr.Tracking` that a Lua table gives, calling the method of the table with the name of each function. Where a runtime or an extension publishes what it tracks of a session of XR: the hands of the person and the planes, the meshes and the anchors of the world around them, in the space of the session at the moment that the frame of `beginFrame` shows. The engine makes one for every runtime and every extension of each session, so the numbers of the planes, the meshes and the anchors of one never meet those of another, and keeps what each one published until it publishes it again, removes it or the session ends. Every call comes from the frame thread while the session begins its frame, from the runtime inside `beginFrame` or from an extension inside its `update`.
class ScriptedTracking final : public haylen::xr::TrackingProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTracking() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.xr.Tracking";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void setHand(const haylen::xr::TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints) override {
        // clang-format off
        runMethod("setHand", [&](lua_State* L) {
            pushXrTrackingHand(L, hand);
            pushXrTrackingJointList(L, joints);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void removeHand(haylen::xr::SessionClient::Handedness handedness) noexcept override {
        try {
            // clang-format off
            runMethod("removeHand", [&](lua_State* L) {
                haylen::lua::Stack::push(L, handedness);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setPlane(const haylen::xr::TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon) override {
        // clang-format off
        runMethod("setPlane", [&](lua_State* L) {
            pushXrTrackingPlane(L, plane);
            pushVec2List(L, polygon);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void removePlane(std::uint64_t id) override {
        // clang-format off
        runMethod("removePlane", [&](lua_State* L) {
            haylen::lua::Stack::push(L, id);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setMesh(const haylen::xr::TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const uint32_t> indices) override {
        // clang-format off
        runMethod("setMesh", [&](lua_State* L) {
            pushXrTrackingSceneMesh(L, mesh);
            pushVec3List(L, vertices);
            pushU32List(L, indices);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void removeMesh(std::uint64_t id) override {
        // clang-format off
        runMethod("removeMesh", [&](lua_State* L) {
            haylen::lua::Stack::push(L, id);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setAnchor(const haylen::xr::TrackingClient::Anchor& anchor) override {
        // clang-format off
        runMethod("setAnchor", [&](lua_State* L) {
            pushXrTrackingAnchor(L, anchor);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void removeAnchor(std::uint64_t id) override {
        // clang-format off
        runMethod("removeAnchor", [&](lua_State* L) {
            haylen::lua::Stack::push(L, id);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushU32List(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushVec2List(lua_State* L, std::span<const HaylenVec2> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushVec3List(lua_State* L, std::span<const HaylenVec3> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushXrSessionLocation(lua_State* L, const haylen::xr::SessionClient::Location& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.tracked);
        lua_setfield(L, -2, "tracked");
        pushXrSessionPose(L, value.pose);
        lua_setfield(L, -2, "pose");
    }

    static void pushXrSessionPose(lua_State* L, const haylen::xr::SessionClient::Pose& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.orientation);
        lua_setfield(L, -2, "orientation");
    }

    static void pushXrTrackingAnchor(lua_State* L, const haylen::xr::TrackingClient::Anchor& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        pushXrSessionLocation(L, value.location);
        lua_setfield(L, -2, "location");
        haylen::lua::Stack::push(L, value.persistentId);
        lua_setfield(L, -2, "persistentId");
        haylen::lua::Stack::push(L, value.label);
        lua_setfield(L, -2, "label");
    }

    static void pushXrTrackingHand(lua_State* L, const haylen::xr::TrackingClient::Hand& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.handedness);
        lua_setfield(L, -2, "handedness");
        haylen::lua::Stack::push(L, value.pinch);
        lua_setfield(L, -2, "pinch");
        pushXrSessionLocation(L, value.aim);
        lua_setfield(L, -2, "aim");
    }

    static void pushXrTrackingJoint(lua_State* L, const haylen::xr::TrackingClient::Joint& value) {
        lua_createtable(L, 0, 2);
        pushXrSessionLocation(L, value.location);
        lua_setfield(L, -2, "location");
        haylen::lua::Stack::push(L, value.radius);
        lua_setfield(L, -2, "radius");
    }

    static void pushXrTrackingJointList(lua_State* L, std::span<const HaylenXrTrackingJoint> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushXrTrackingJoint(L, haylen::xr::TrackingClient::Joint::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushXrTrackingPlane(lua_State* L, const haylen::xr::TrackingClient::Plane& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        pushXrSessionPose(L, value.pose);
        lua_setfield(L, -2, "pose");
        haylen::lua::Stack::push(L, value.alignment);
        lua_setfield(L, -2, "alignment");
        haylen::lua::Stack::push(L, value.label);
        lua_setfield(L, -2, "label");
    }

    static void pushXrTrackingSceneMesh(lua_State* L, const haylen::xr::TrackingClient::SceneMesh& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        pushXrSessionPose(L, value.pose);
        lua_setfield(L, -2, "pose");
        haylen::lua::Stack::push(L, value.label);
        lua_setfield(L, -2, "label");
    }
};

} // namespace haylen::lua::xr
