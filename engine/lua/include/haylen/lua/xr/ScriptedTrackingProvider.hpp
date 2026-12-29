// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0d695defa2e5526013b644c7c05b0cbe9affd4feb34cf688fa560fdb345afdae`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "haylen/xr/TrackingProvider.hpp"

namespace haylen::lua::xr {

// The provider of the interface `haylen.xr.Tracking` that a Lua table gives, calling the method of the table with the name of each function. Where a runtime or an extension publishes what it tracks of a session of XR: the hands, the body and the face of a person, the planes, the meshes and the anchors of the world around them and the hits of the hit tests of the app, in the space of the session at the moment that the frame of `beginFrame` shows, and what a runtime of augmented reality sees of the world, the image of its camera, the light around the person and the depth of the room. The engine makes one for every runtime and every extension of each session, so the numbers of the planes, the meshes and the anchors of one never meet those of another, and keeps what each one published until it publishes it again, removes it or the session ends. Every call comes from the frame thread while the session begins its frame, from the runtime inside `beginFrame` or from an extension inside its `update`.
class ScriptedTrackingProvider final : public haylen::xr::TrackingProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTrackingProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.xr.Tracking";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"setHand", "removeHand", "setPlane", "removePlane", "setMesh", "removeMesh", "setAnchor", "removeAnchor", "setHits", "setCamera", "setCameraPixels", "removeCamera", "setLight", "removeLight", "setDepth", "removeDepth", "setBody", "removeBody", "setFace", "removeFace"});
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

    void setHits(std::uint64_t test, std::span<const HaylenXrTrackingHit> hits) override {
        // clang-format off
        runMethod("setHits", [&](lua_State* L) {
            haylen::lua::Stack::push(L, test);
            pushXrTrackingHitList(L, hits);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setCamera(const haylen::xr::TrackingClient::CameraImage& image, const haylen::gpu::PlatformFrame& frame, double timestamp, HaylenCallback released) override {
        // clang-format off
        runMethod("setCamera", [&](lua_State* L) {
            pushXrTrackingCameraImage(L, image);
            pushGpuPlatformFrame(L, frame);
            haylen::lua::Stack::push(L, timestamp);
            haylen::lua::ContractValues::pushCallback(L, released, &callXrTrackingCameraReleased);
            callCompleting(L, "setCamera", 4);
        });
        // clang-format on
    }

    void setCameraPixels(const haylen::xr::TrackingClient::CameraImage& image, const haylen::xr::TrackingClient::CameraPixels& pixels) override {
        // clang-format off
        runMethod("setCameraPixels", [&](lua_State* L) {
            pushXrTrackingCameraImage(L, image);
            pushXrTrackingCameraPixels(L, pixels);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void removeCamera(std::uint32_t view) override {
        // clang-format off
        runMethod("removeCamera", [&](lua_State* L) {
            haylen::lua::Stack::push(L, view);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setLight(const haylen::xr::TrackingClient::Light& light, std::span<const HaylenVec3> harmonics) override {
        // clang-format off
        runMethod("setLight", [&](lua_State* L) {
            pushXrTrackingLight(L, light);
            pushVec3List(L, harmonics);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void removeLight() override {
        // clang-format off
        runMethod("removeLight", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void setDepth(const haylen::xr::TrackingClient::Depth& depth) override {
        // clang-format off
        runMethod("setDepth", [&](lua_State* L) {
            pushXrTrackingDepth(L, depth);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void removeDepth(std::uint32_t view) override {
        // clang-format off
        runMethod("removeDepth", [&](lua_State* L) {
            haylen::lua::Stack::push(L, view);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setBody(std::span<const HaylenXrTrackingBodyJoint> joints) override {
        // clang-format off
        runMethod("setBody", [&](lua_State* L) {
            pushXrTrackingBodyJointList(L, joints);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void removeBody() noexcept override {
        try {
            // clang-format off
            runMethod("removeBody", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setFace(const haylen::xr::TrackingClient::Face& face, std::span<const float> weights) override {
        // clang-format off
        runMethod("setFace", [&](lua_State* L) {
            pushXrTrackingFace(L, face);
            pushF32List(L, weights);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void removeFace() noexcept override {
        try {
            // clang-format off
            runMethod("removeFace", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    static void callXrTrackingCameraReleased(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        const haylen::xr::TrackingClient::CameraReleased value = readXrTrackingCameraReleased(L, index);
        const HaylenXrTrackingCameraReleased converted = haylen::xr::TrackingClient::CameraReleased::toC(value);
        callback.invoke(converted.header);
    }

    static void pushF32List(lua_State* L, std::span<const float> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushGpuPlatformFrame(lua_State* L, const haylen::gpu::PlatformFrame& value) {
        lua_createtable(L, 0, 17);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.handle);
        lua_setfield(L, -2, "handle");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.format);
        lua_setfield(L, -2, "format");
        haylen::lua::Stack::push(L, value.matrix);
        lua_setfield(L, -2, "matrix");
        haylen::lua::Stack::push(L, value.range);
        lua_setfield(L, -2, "range");
        haylen::lua::Stack::push(L, value.stride);
        lua_setfield(L, -2, "stride");
        haylen::lua::Stack::push(L, value.offset);
        lua_setfield(L, -2, "offset");
        haylen::lua::Stack::push(L, value.hasChromaHandle);
        lua_setfield(L, -2, "hasChromaHandle");
        haylen::lua::Stack::push(L, value.chromaHandle);
        lua_setfield(L, -2, "chromaHandle");
        haylen::lua::Stack::push(L, value.chromaStride);
        lua_setfield(L, -2, "chromaStride");
        haylen::lua::Stack::push(L, value.chromaOffset);
        lua_setfield(L, -2, "chromaOffset");
        haylen::lua::Stack::push(L, value.modifier);
        lua_setfield(L, -2, "modifier");
        haylen::lua::Stack::push(L, value.hasFence);
        lua_setfield(L, -2, "hasFence");
        haylen::lua::Stack::push(L, value.fence);
        lua_setfield(L, -2, "fence");
        haylen::lua::Stack::push(L, value.fenceValue);
        lua_setfield(L, -2, "fenceValue");
    }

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

    static void pushXrTrackingBodyJoint(lua_State* L, const haylen::xr::TrackingClient::BodyJoint& value) {
        lua_createtable(L, 0, 2);
        pushXrSessionLocation(L, value.location);
        lua_setfield(L, -2, "location");
        haylen::lua::Stack::push(L, value.confidence);
        lua_setfield(L, -2, "confidence");
    }

    static void pushXrTrackingBodyJointList(lua_State* L, std::span<const HaylenXrTrackingBodyJoint> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushXrTrackingBodyJoint(L, haylen::xr::TrackingClient::BodyJoint::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushXrTrackingCameraImage(lua_State* L, const haylen::xr::TrackingClient::CameraImage& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.view);
        lua_setfield(L, -2, "view");
        haylen::lua::Stack::push(L, value.u);
        lua_setfield(L, -2, "u");
        haylen::lua::Stack::push(L, value.v);
        lua_setfield(L, -2, "v");
    }

    static void pushXrTrackingCameraPixels(lua_State* L, const haylen::xr::TrackingClient::CameraPixels& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::ContractValues::pushBytes(L, value.pixels);
        lua_setfield(L, -2, "pixels");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.stride);
        lua_setfield(L, -2, "stride");
        haylen::lua::Stack::push(L, value.timestamp);
        lua_setfield(L, -2, "timestamp");
    }

    static void pushXrTrackingDepth(lua_State* L, const haylen::xr::TrackingClient::Depth& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.view);
        lua_setfield(L, -2, "view");
        haylen::lua::ContractValues::pushBytes(L, value.pixels);
        lua_setfield(L, -2, "pixels");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.stride);
        lua_setfield(L, -2, "stride");
        haylen::lua::Stack::push(L, value.unit);
        lua_setfield(L, -2, "unit");
        haylen::lua::Stack::push(L, value.u);
        lua_setfield(L, -2, "u");
        haylen::lua::Stack::push(L, value.v);
        lua_setfield(L, -2, "v");
    }

    static void pushXrTrackingFace(lua_State* L, const haylen::xr::TrackingClient::Face& value) {
        lua_createtable(L, 0, 3);
        pushXrSessionLocation(L, value.location);
        lua_setfield(L, -2, "location");
        haylen::lua::Stack::push(L, value.upperConfidence);
        lua_setfield(L, -2, "upperConfidence");
        haylen::lua::Stack::push(L, value.lowerConfidence);
        lua_setfield(L, -2, "lowerConfidence");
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

    static void pushXrTrackingHit(lua_State* L, const haylen::xr::TrackingClient::Hit& value) {
        lua_createtable(L, 0, 4);
        pushXrSessionPose(L, value.pose);
        lua_setfield(L, -2, "pose");
        haylen::lua::Stack::push(L, value.distance);
        lua_setfield(L, -2, "distance");
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.plane);
        lua_setfield(L, -2, "plane");
    }

    static void pushXrTrackingHitList(lua_State* L, std::span<const HaylenXrTrackingHit> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushXrTrackingHit(L, haylen::xr::TrackingClient::Hit::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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

    static void pushXrTrackingLight(lua_State* L, const haylen::xr::TrackingClient::Light& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.ambientIntensity);
        lua_setfield(L, -2, "ambientIntensity");
        haylen::lua::Stack::push(L, value.ambientColor);
        lua_setfield(L, -2, "ambientColor");
        haylen::lua::Stack::push(L, value.mainIntensity);
        lua_setfield(L, -2, "mainIntensity");
        haylen::lua::Stack::push(L, value.mainColor);
        lua_setfield(L, -2, "mainColor");
        haylen::lua::Stack::push(L, value.mainDirection);
        lua_setfield(L, -2, "mainDirection");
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

    [[nodiscard]] static haylen::xr::TrackingClient::CameraReleased readXrTrackingCameraReleased(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::CameraReleased result;
        haylen::lua::ContractValues::readField(L, table, "view", [&] { result.view = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "timestamp", [&] { result.timestamp = haylen::lua::Stack::read<double>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::xr
