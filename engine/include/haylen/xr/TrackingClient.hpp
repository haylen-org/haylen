// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `52d03eb06d92265089ce2e5e3a13ea81e6cfbe4cc6db95e34fde295293ac9b46`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// The client of the interface `haylen.xr.Tracking`, which calls the table of its provider. Where a runtime or an extension publishes what it tracks of a session of XR: the hands of the person and the planes, the meshes and the anchors of the world around them, in the space of the session at the moment that the frame of `beginFrame` shows. The engine makes one for every runtime and every extension of each session, so the numbers of the planes, the meshes and the anchors of one never meet those of another, and keeps what each one published until it publishes it again, removes it or the session ends. Every call comes from the frame thread while the session begins its frame, from the runtime inside `beginFrame` or from an extension inside its `update`.
class TrackingClient final {
  public:
    // Which way a plane of the world lies.
    enum class PlaneAlignment : std::uint32_t {
        Horizontal,
        Vertical,
        Arbitrary,
    };

    // A joint of a hand.
    struct Joint {
        SessionClient::Location location{};
        float radius{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingJoint toC(const Joint& value) noexcept {
            HaylenXrTrackingJoint result{};
            result.header.type = HAYLEN_XR_TRACKING_JOINT_TYPE;
            result.header.next = value.next;
            result.location = SessionClient::Location::toC(value.location);
            result.radius = value.radius;
            return result;
        }
        [[nodiscard]] static Joint fromC(const HaylenXrTrackingJoint& value) noexcept {
            Joint result;
            result.location = SessionClient::Location::fromC(value.location);
            result.radius = value.radius;
            result.next = value.header.next;
            return result;
        }
    };

    // A hand of the person that the runtime tracks.
    struct Hand {
        SessionClient::Handedness handedness{};
        float pinch{};
        SessionClient::Location aim{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingHand toC(const Hand& value) noexcept {
            HaylenXrTrackingHand result{};
            result.header.type = HAYLEN_XR_TRACKING_HAND_TYPE;
            result.header.next = value.next;
            result.handedness = static_cast<std::uint32_t>(value.handedness);
            result.pinch = value.pinch;
            result.aim = SessionClient::Location::toC(value.aim);
            return result;
        }
        [[nodiscard]] static Hand fromC(const HaylenXrTrackingHand& value) noexcept {
            Hand result;
            result.handedness = static_cast<SessionClient::Handedness>(value.handedness);
            result.pinch = value.pinch;
            result.aim = SessionClient::Location::fromC(value.aim);
            result.next = value.header.next;
            return result;
        }
    };

    // A flat surface of the world around the person.
    struct Plane {
        std::uint64_t id{};
        SessionClient::Pose pose{};
        TrackingClient::PlaneAlignment alignment{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingPlane toC(const Plane& value) noexcept {
            HaylenXrTrackingPlane result{};
            result.header.type = HAYLEN_XR_TRACKING_PLANE_TYPE;
            result.header.next = value.next;
            result.id = value.id;
            result.pose = SessionClient::Pose::toC(value.pose);
            result.alignment = static_cast<std::uint32_t>(value.alignment);
            result.label = haylen::core::ContractValues::toC(value.label);
            return result;
        }
        [[nodiscard]] static Plane fromC(const HaylenXrTrackingPlane& value) noexcept {
            Plane result;
            result.id = value.id;
            result.pose = SessionClient::Pose::fromC(value.pose);
            result.alignment = static_cast<TrackingClient::PlaneAlignment>(value.alignment);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.next = value.header.next;
            return result;
        }
    };

    // A mesh of the surfaces of the world around the person.
    struct SceneMesh {
        std::uint64_t id{};
        SessionClient::Pose pose{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingSceneMesh toC(const SceneMesh& value) noexcept {
            HaylenXrTrackingSceneMesh result{};
            result.header.type = HAYLEN_XR_TRACKING_SCENE_MESH_TYPE;
            result.header.next = value.next;
            result.id = value.id;
            result.pose = SessionClient::Pose::toC(value.pose);
            result.label = haylen::core::ContractValues::toC(value.label);
            return result;
        }
        [[nodiscard]] static SceneMesh fromC(const HaylenXrTrackingSceneMesh& value) noexcept {
            SceneMesh result;
            result.id = value.id;
            result.pose = SessionClient::Pose::fromC(value.pose);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.next = value.header.next;
            return result;
        }
    };

    // A place fixed to the world, which the runtime follows as it learns more of the world.
    struct Anchor {
        std::uint64_t id{};
        SessionClient::Location location{};
        std::string_view persistentId{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingAnchor toC(const Anchor& value) noexcept {
            HaylenXrTrackingAnchor result{};
            result.header.type = HAYLEN_XR_TRACKING_ANCHOR_TYPE;
            result.header.next = value.next;
            result.id = value.id;
            result.location = SessionClient::Location::toC(value.location);
            result.persistentId = haylen::core::ContractValues::toC(value.persistentId);
            result.label = haylen::core::ContractValues::toC(value.label);
            return result;
        }
        [[nodiscard]] static Anchor fromC(const HaylenXrTrackingAnchor& value) noexcept {
            Anchor result;
            result.id = value.id;
            result.location = SessionClient::Location::fromC(value.location);
            result.persistentId = haylen::core::ContractValues::fromC(value.persistentId);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.xr.Tracking";

    TrackingClient() = default;
    explicit TrackingClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrTrackingTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void setHand(const TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints) const {
        const HaylenXrTrackingHand handValue = TrackingClient::Hand::toC(hand);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setHand(self, &handValue, joints.data(), joints.size(), failure.getError());
        failure.check(code, kName, "setHand");
    }

    void removeHand(SessionClient::Handedness handedness) const noexcept {
        table->removeHand(self, static_cast<std::uint32_t>(handedness));
    }

    void setPlane(const TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon) const {
        const HaylenXrTrackingPlane planeValue = TrackingClient::Plane::toC(plane);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPlane(self, &planeValue, polygon.data(), polygon.size(), failure.getError());
        failure.check(code, kName, "setPlane");
    }

    void removePlane(std::uint64_t id) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removePlane(self, id, failure.getError());
        failure.check(code, kName, "removePlane");
    }

    void setMesh(const TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const uint32_t> indices) const {
        const HaylenXrTrackingSceneMesh meshValue = TrackingClient::SceneMesh::toC(mesh);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMesh(self, &meshValue, vertices.data(), vertices.size(), indices.data(), indices.size(), failure.getError());
        failure.check(code, kName, "setMesh");
    }

    void removeMesh(std::uint64_t id) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeMesh(self, id, failure.getError());
        failure.check(code, kName, "removeMesh");
    }

    void setAnchor(const TrackingClient::Anchor& anchor) const {
        const HaylenXrTrackingAnchor anchorValue = TrackingClient::Anchor::toC(anchor);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setAnchor(self, &anchorValue, failure.getError());
        failure.check(code, kName, "setAnchor");
    }

    void removeAnchor(std::uint64_t id) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeAnchor(self, id, failure.getError());
        failure.check(code, kName, "removeAnchor");
    }

  private:
    const HaylenXrTrackingTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::TrackingClient::PlaneAlignment> : EnumTable<haylen::xr::TrackingClient::PlaneAlignment> {
    static constexpr std::array<Entry, 3> kNames{{{"horizontal", Value::Horizontal}, {"vertical", Value::Vertical}, {"arbitrary", Value::Arbitrary}}};
};

} // namespace haylen::core
