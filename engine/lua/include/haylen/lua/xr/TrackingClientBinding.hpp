// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d5fd84402780c86a6e592edaf931a387c07e5c68b5fd83b7ed809d54565387ca`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/ColorMatrix.hpp"
#include "haylen/gpu/ColorRange.hpp"
#include "haylen/gpu/FrameFormat.hpp"
#include "haylen/gpu/FrameKind.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::lua::xr {

// The client of the interface `haylen.xr.Tracking` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Where a runtime or an extension publishes what it tracks of a session of XR: the hands, the body and the face of a person, the planes, the meshes and the anchors of the world around them and the hits of the hit tests of the app, in the space of the session at the moment that the frame of `beginFrame` shows, and what a runtime of augmented reality sees of the world, the image of its camera, the light around the person and the depth of the room. The engine makes one for every runtime and every extension of each session, so the numbers of the planes, the meshes and the anchors of one never meet those of another, and keeps what each one published until it publishes it again, removes it or the session ends. Every call comes from the frame thread while the session begins its frame, from the runtime inside `beginFrame` or from an extension inside its `update`.
class TrackingClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.xr.Tracking";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 21> methods{{
            {"setHand", &setHand}, {"removeHand", &removeHand}, {"setPlane", &setPlane}, {"removePlane", &removePlane}, {"setMesh", &setMesh}, {"removeMesh", &removeMesh}, {"setAnchor", &setAnchor}, {"removeAnchor", &removeAnchor}, {"setHits", &setHits}, {"setCamera", &setCamera}, {"setCameraPixels", &setCameraPixels}, {"removeCamera", &removeCamera}, {"setLight", &setLight}, {"removeLight", &removeLight}, {"setDepth", &setDepth}, {"removeDepth", &removeDepth}, {"setBody", &setBody}, {"removeBody", &removeBody}, {"setFace", &setFace}, {"removeFace", &removeFace}, {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int setHand(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto hand = readXrTrackingHand(L, 2);
            const auto joints = readXrTrackingJointList(L, 3, storage);
            client.setHand(hand, joints);
            return 0;
        });
        // clang-format on
    }

    static int removeHand(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto handedness = haylen::lua::Stack::read<haylen::xr::SessionClient::Handedness>(L, 2);
            client.removeHand(handedness);
            return 0;
        });
        // clang-format on
    }

    static int setPlane(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto plane = readXrTrackingPlane(L, 2, storage);
            const auto polygon = readVec2List(L, 3, storage);
            client.setPlane(plane, polygon);
            return 0;
        });
        // clang-format on
    }

    static int removePlane(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removePlane(id);
            return 0;
        });
        // clang-format on
    }

    static int setMesh(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto mesh = readXrTrackingSceneMesh(L, 2, storage);
            const auto vertices = readVec3List(L, 3, storage);
            const auto indices = readU32List(L, 4, storage);
            client.setMesh(mesh, vertices, indices);
            return 0;
        });
        // clang-format on
    }

    static int removeMesh(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removeMesh(id);
            return 0;
        });
        // clang-format on
    }

    static int setAnchor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto anchor = readXrTrackingAnchor(L, 2, storage);
            client.setAnchor(anchor);
            return 0;
        });
        // clang-format on
    }

    static int removeAnchor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removeAnchor(id);
            return 0;
        });
        // clang-format on
    }

    static int setHits(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto test = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto hits = readXrTrackingHitList(L, 3, storage);
            client.setHits(test, hits);
            return 0;
        });
        // clang-format on
    }

    static int setCamera(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto image = readXrTrackingCameraImage(L, 2);
            const auto frame = readGpuPlatformFrame(L, 3);
            const auto timestamp = haylen::lua::Stack::read<double>(L, 4);
            const auto released = haylen::lua::ContractValues::readCallback(L, 5, &pushCXrTrackingCameraReleased);
            client.setCamera(image, frame, timestamp, released);
            return 0;
        });
        // clang-format on
    }

    static int setCameraPixels(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto image = readXrTrackingCameraImage(L, 2);
            const auto pixels = readXrTrackingCameraPixels(L, 3, storage);
            client.setCameraPixels(image, pixels);
            return 0;
        });
        // clang-format on
    }

    static int removeCamera(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto view = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.removeCamera(view);
            return 0;
        });
        // clang-format on
    }

    static int setLight(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto light = readXrTrackingLight(L, 2);
            const auto harmonics = readVec3List(L, 3, storage);
            client.setLight(light, harmonics);
            return 0;
        });
        // clang-format on
    }

    static int removeLight(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.removeLight();
            return 0;
        });
        // clang-format on
    }

    static int setDepth(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto depth = readXrTrackingDepth(L, 2, storage);
            client.setDepth(depth);
            return 0;
        });
        // clang-format on
    }

    static int removeDepth(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto view = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.removeDepth(view);
            return 0;
        });
        // clang-format on
    }

    static int setBody(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto joints = readXrTrackingBodyJointList(L, 2, storage);
            client.setBody(joints);
            return 0;
        });
        // clang-format on
    }

    static int removeBody(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.removeBody();
            return 0;
        });
        // clang-format on
    }

    static int setFace(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto face = readXrTrackingFace(L, 2);
            const auto weights = readF32List(L, 3, storage);
            client.setFace(face, weights);
            return 0;
        });
        // clang-format on
    }

    static int removeFace(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.removeFace();
            return 0;
        });
        // clang-format on
    }

    static void pushCXrTrackingCameraReleased(lua_State* L, const void* value) {
        pushXrTrackingCameraReleased(L, haylen::xr::TrackingClient::CameraReleased::fromC(*static_cast<const HaylenXrTrackingCameraReleased*>(value)));
    }

    static void pushXrTrackingCameraReleased(lua_State* L, const haylen::xr::TrackingClient::CameraReleased& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.view);
        lua_setfield(L, -2, "view");
        haylen::lua::Stack::push(L, value.timestamp);
        lua_setfield(L, -2, "timestamp");
    }

    [[nodiscard]] static std::span<const float> readF32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<float> items = storage.makeItems<float>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<float>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::gpu::PlatformFrame readGpuPlatformFrame(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::gpu::PlatformFrame result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::gpu::FrameKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "handle");
        if (!lua_isnil(L, -1)) {
            result.handle = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "format");
        if (!lua_isnil(L, -1)) {
            result.format = haylen::lua::Stack::read<haylen::gpu::FrameFormat>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "matrix");
        if (!lua_isnil(L, -1)) {
            result.matrix = haylen::lua::Stack::read<haylen::gpu::ColorMatrix>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "range");
        if (!lua_isnil(L, -1)) {
            result.range = haylen::lua::Stack::read<haylen::gpu::ColorRange>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "stride");
        if (!lua_isnil(L, -1)) {
            result.stride = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "offset");
        if (!lua_isnil(L, -1)) {
            result.offset = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "chromaHandle");
        if (!lua_isnil(L, -1)) {
            result.chromaHandle = haylen::lua::Stack::read<std::int64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "chromaStride");
        if (!lua_isnil(L, -1)) {
            result.chromaStride = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "chromaOffset");
        if (!lua_isnil(L, -1)) {
            result.chromaOffset = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "modifier");
        if (!lua_isnil(L, -1)) {
            result.modifier = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fence");
        if (!lua_isnil(L, -1)) {
            result.fence = haylen::lua::Stack::read<std::int64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fenceValue");
        if (!lua_isnil(L, -1)) {
            result.fenceValue = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const uint32_t> readU32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static std::span<const HaylenVec2> readVec2List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVec2> items = storage.makeItems<HaylenVec2>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Vec2>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static std::span<const HaylenVec3> readVec3List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVec3> items = storage.makeItems<HaylenVec3>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Vec3>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::SessionClient::Location readXrSessionLocation(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Location result;
        lua_getfield(L, table, "tracked");
        if (!lua_isnil(L, -1)) {
            result.tracked = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient::Pose readXrSessionPose(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Pose result;
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "orientation");
        if (!lua_isnil(L, -1)) {
            result.orientation = haylen::lua::Stack::read<haylen::math::Quat>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Anchor readXrTrackingAnchor(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Anchor result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "location");
        if (!lua_isnil(L, -1)) {
            result.location = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "persistentId");
        if (!lua_isnil(L, -1)) {
            result.persistentId = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "label");
        if (!lua_isnil(L, -1)) {
            result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::BodyJoint readXrTrackingBodyJoint(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::BodyJoint result;
        lua_getfield(L, table, "location");
        if (!lua_isnil(L, -1)) {
            result.location = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "confidence");
        if (!lua_isnil(L, -1)) {
            result.confidence = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenXrTrackingBodyJoint> readXrTrackingBodyJointList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenXrTrackingBodyJoint> items = storage.makeItems<HaylenXrTrackingBodyJoint>(count);
        const std::span<haylen::xr::TrackingClient::BodyJoint> values = storage.makeItems<haylen::xr::TrackingClient::BodyJoint>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readXrTrackingBodyJoint(L, -1);
            items[position] = haylen::xr::TrackingClient::BodyJoint::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::CameraImage readXrTrackingCameraImage(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::CameraImage result;
        lua_getfield(L, table, "view");
        if (!lua_isnil(L, -1)) {
            result.view = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "u");
        if (!lua_isnil(L, -1)) {
            result.u = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "v");
        if (!lua_isnil(L, -1)) {
            result.v = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::CameraPixels readXrTrackingCameraPixels(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::CameraPixels result;
        lua_getfield(L, table, "pixels");
        if (!lua_isnil(L, -1)) {
            result.pixels = haylen::lua::ContractValues::readBytes(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "stride");
        if (!lua_isnil(L, -1)) {
            result.stride = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "timestamp");
        if (!lua_isnil(L, -1)) {
            result.timestamp = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Depth readXrTrackingDepth(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Depth result;
        lua_getfield(L, table, "view");
        if (!lua_isnil(L, -1)) {
            result.view = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pixels");
        if (!lua_isnil(L, -1)) {
            result.pixels = haylen::lua::ContractValues::readBytes(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "stride");
        if (!lua_isnil(L, -1)) {
            result.stride = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "unit");
        if (!lua_isnil(L, -1)) {
            result.unit = haylen::lua::Stack::read<haylen::xr::TrackingClient::DepthUnit>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "u");
        if (!lua_isnil(L, -1)) {
            result.u = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "v");
        if (!lua_isnil(L, -1)) {
            result.v = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Face readXrTrackingFace(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Face result;
        lua_getfield(L, table, "location");
        if (!lua_isnil(L, -1)) {
            result.location = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "upperConfidence");
        if (!lua_isnil(L, -1)) {
            result.upperConfidence = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "lowerConfidence");
        if (!lua_isnil(L, -1)) {
            result.lowerConfidence = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Hand readXrTrackingHand(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Hand result;
        lua_getfield(L, table, "handedness");
        if (!lua_isnil(L, -1)) {
            result.handedness = haylen::lua::Stack::read<haylen::xr::SessionClient::Handedness>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pinch");
        if (!lua_isnil(L, -1)) {
            result.pinch = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "aim");
        if (!lua_isnil(L, -1)) {
            result.aim = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Hit readXrTrackingHit(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Hit result;
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "distance");
        if (!lua_isnil(L, -1)) {
            result.distance = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::xr::SessionClient::HitKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "plane");
        if (!lua_isnil(L, -1)) {
            result.plane = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenXrTrackingHit> readXrTrackingHitList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenXrTrackingHit> items = storage.makeItems<HaylenXrTrackingHit>(count);
        const std::span<haylen::xr::TrackingClient::Hit> values = storage.makeItems<haylen::xr::TrackingClient::Hit>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readXrTrackingHit(L, -1);
            items[position] = haylen::xr::TrackingClient::Hit::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Joint readXrTrackingJoint(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Joint result;
        lua_getfield(L, table, "location");
        if (!lua_isnil(L, -1)) {
            result.location = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "radius");
        if (!lua_isnil(L, -1)) {
            result.radius = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenXrTrackingJoint> readXrTrackingJointList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenXrTrackingJoint> items = storage.makeItems<HaylenXrTrackingJoint>(count);
        const std::span<haylen::xr::TrackingClient::Joint> values = storage.makeItems<haylen::xr::TrackingClient::Joint>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readXrTrackingJoint(L, -1);
            items[position] = haylen::xr::TrackingClient::Joint::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Light readXrTrackingLight(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Light result;
        lua_getfield(L, table, "ambientIntensity");
        if (!lua_isnil(L, -1)) {
            result.ambientIntensity = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "ambientColor");
        if (!lua_isnil(L, -1)) {
            result.ambientColor = haylen::lua::Stack::read<haylen::math::Color>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "mainIntensity");
        if (!lua_isnil(L, -1)) {
            result.mainIntensity = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "mainColor");
        if (!lua_isnil(L, -1)) {
            result.mainColor = haylen::lua::Stack::read<haylen::math::Color>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "mainDirection");
        if (!lua_isnil(L, -1)) {
            result.mainDirection = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Plane readXrTrackingPlane(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Plane result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "alignment");
        if (!lua_isnil(L, -1)) {
            result.alignment = haylen::lua::Stack::read<haylen::xr::TrackingClient::PlaneAlignment>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "label");
        if (!lua_isnil(L, -1)) {
            result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::SceneMesh readXrTrackingSceneMesh(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::SceneMesh result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "label");
        if (!lua_isnil(L, -1)) {
            result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::xr
