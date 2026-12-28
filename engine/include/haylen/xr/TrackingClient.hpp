// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `cfb7ac55659cc4052007eff11cb7bcbaffe66bb5f631bb47f5aa9a5dddb820fb`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// The client of the interface `haylen.xr.Tracking`, which calls the table of its provider. Where a runtime or an extension publishes what it tracks of a session of XR: the hands, the body and the face of a person, the planes, the meshes and the anchors of the world around them and the hits of the hit tests of the app, in the space of the session at the moment that the frame of `beginFrame` shows, and what a runtime of augmented reality sees of the world, the image of its camera, the light around the person and the depth of the room. The engine makes one for every runtime and every extension of each session, so the numbers of the planes, the meshes and the anchors of one never meet those of another, and keeps what each one published until it publishes it again, removes it or the session ends. Every call comes from the frame thread while the session begins its frame, from the runtime inside `beginFrame` or from an extension inside its `update`.
class TrackingClient final {
  public:
    // The values of the pixels of a depth image of the world.
    enum class DepthUnit : std::uint32_t {
        Millimeters,
        Meters,
    };

    // Which way a plane of the world lies.
    enum class PlaneAlignment : std::uint32_t {
        Horizontal,
        Vertical,
        Arbitrary,
    };

    // A place where the ray of a hit test meets the world.
    struct Hit {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.Hit";

        SessionClient::Pose pose{};
        float distance{};
        SessionClient::HitKind kind{};
        std::uint64_t plane{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingHit toC(const Hit& value) noexcept {
            HaylenXrTrackingHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.pose = SessionClient::Pose::toC(value.pose);
            result.distance = value.distance;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.plane = value.plane;
            return result;
        }
        [[nodiscard]] static Hit fromC(const HaylenXrTrackingHit& value) noexcept {
            Hit result;
            result.pose = SessionClient::Pose::fromC(value.pose);
            result.distance = value.distance;
            result.kind = static_cast<SessionClient::HitKind>(value.kind);
            result.plane = value.plane;
            result.next = value.header.next;
            return result;
        }
    };

    // Where the image of a camera lies in a view of a session, which a runtime of augmented reality on a phone publishes for every frame of its camera, and which the engine shows behind what the app draws in that view. A point of the viewport of the view, from 0 at its top left to 1 at its bottom right, reads the image at the texture coordinates `u.x * x + u.y * y + u.z` and `v.x * x + v.y * y + v.z`, from 0 at the top left of the image to 1 at its bottom right, which turns and crops the image of the sensor to the screen.
    struct CameraImage {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_CAMERA_IMAGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.CameraImage";

        std::uint32_t view{};
        haylen::math::Vec3 u{};
        haylen::math::Vec3 v{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingCameraImage toC(const CameraImage& value) noexcept {
            HaylenXrTrackingCameraImage result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.view = value.view;
            result.u = haylen::core::ContractValues::toC(value.u);
            result.v = haylen::core::ContractValues::toC(value.v);
            return result;
        }
        [[nodiscard]] static CameraImage fromC(const HaylenXrTrackingCameraImage& value) noexcept {
            CameraImage result;
            result.view = value.view;
            result.u = haylen::core::ContractValues::fromC(value.u);
            result.v = haylen::core::ContractValues::fromC(value.v);
            result.next = value.header.next;
            return result;
        }
    };

    // An image of a camera in RGBA pixels of sRGB colors, which the engine copies, for a runtime whose camera hands its images to the CPU.
    struct CameraPixels {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_CAMERA_PIXELS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.CameraPixels";

        std::span<const std::byte> pixels{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t stride{};
        double timestamp{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingCameraPixels toC(const CameraPixels& value) noexcept {
            HaylenXrTrackingCameraPixels result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.pixels = haylen::core::ContractValues::toC(value.pixels);
            result.width = value.width;
            result.height = value.height;
            result.stride = value.stride;
            result.timestamp = value.timestamp;
            return result;
        }
        [[nodiscard]] static CameraPixels fromC(const HaylenXrTrackingCameraPixels& value) noexcept {
            CameraPixels result;
            result.pixels = haylen::core::ContractValues::fromC(value.pixels);
            result.width = value.width;
            result.height = value.height;
            result.stride = value.stride;
            result.timestamp = value.timestamp;
            result.next = value.header.next;
            return result;
        }
    };

    // An image of a camera in a buffer of the platform that the engine let go of.
    struct CameraReleased {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_CAMERA_RELEASED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.CameraReleased";

        std::uint32_t view{};
        double timestamp{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingCameraReleased toC(const CameraReleased& value) noexcept {
            HaylenXrTrackingCameraReleased result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.view = value.view;
            result.timestamp = value.timestamp;
            return result;
        }
        [[nodiscard]] static CameraReleased fromC(const HaylenXrTrackingCameraReleased& value) noexcept {
            CameraReleased result;
            result.view = value.view;
            result.timestamp = value.timestamp;
            result.next = value.header.next;
            return result;
        }
    };

    // The light around the person that a runtime of augmented reality estimates from the images of its camera, which the engine lights the world of the session with, in the units of the lights of 3D.
    struct Light {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_LIGHT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.Light";

        float ambientIntensity{};
        haylen::math::Color ambientColor{0.0F, 0.0F, 0.0F, 0.0F};
        float mainIntensity{};
        haylen::math::Color mainColor{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Vec3 mainDirection{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingLight toC(const Light& value) noexcept {
            HaylenXrTrackingLight result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.ambientIntensity = value.ambientIntensity;
            result.ambientColor = haylen::core::ContractValues::toC(value.ambientColor);
            result.mainIntensity = value.mainIntensity;
            result.mainColor = haylen::core::ContractValues::toC(value.mainColor);
            result.mainDirection = haylen::core::ContractValues::toC(value.mainDirection);
            return result;
        }
        [[nodiscard]] static Light fromC(const HaylenXrTrackingLight& value) noexcept {
            Light result;
            result.ambientIntensity = value.ambientIntensity;
            result.ambientColor = haylen::core::ContractValues::fromC(value.ambientColor);
            result.mainIntensity = value.mainIntensity;
            result.mainColor = haylen::core::ContractValues::fromC(value.mainColor);
            result.mainDirection = haylen::core::ContractValues::fromC(value.mainDirection);
            result.next = value.header.next;
            return result;
        }
    };

    // The distance from the camera of a view to the world in every pixel of an image of the depth of the room, which the engine hides what the app draws behind the world with. A point of the viewport of the view, from 0 at its top left to 1 at its bottom right, reads the image at the texture coordinates `u.x * x + u.y * y + u.z` and `v.x * x + v.y * y + v.z`, as the image of the camera does.
    struct Depth {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_DEPTH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.Depth";

        std::uint32_t view{};
        std::span<const std::byte> pixels{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t stride{};
        TrackingClient::DepthUnit unit{};
        haylen::math::Vec3 u{};
        haylen::math::Vec3 v{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingDepth toC(const Depth& value) noexcept {
            HaylenXrTrackingDepth result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.view = value.view;
            result.pixels = haylen::core::ContractValues::toC(value.pixels);
            result.width = value.width;
            result.height = value.height;
            result.stride = value.stride;
            result.unit = static_cast<std::uint32_t>(value.unit);
            result.u = haylen::core::ContractValues::toC(value.u);
            result.v = haylen::core::ContractValues::toC(value.v);
            return result;
        }
        [[nodiscard]] static Depth fromC(const HaylenXrTrackingDepth& value) noexcept {
            Depth result;
            result.view = value.view;
            result.pixels = haylen::core::ContractValues::fromC(value.pixels);
            result.width = value.width;
            result.height = value.height;
            result.stride = value.stride;
            result.unit = static_cast<TrackingClient::DepthUnit>(value.unit);
            result.u = haylen::core::ContractValues::fromC(value.u);
            result.v = haylen::core::ContractValues::fromC(value.v);
            result.next = value.header.next;
            return result;
        }
    };

    // A joint of a hand.
    struct Joint {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_JOINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.Joint";

        SessionClient::Location location{};
        float radius{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingJoint toC(const Joint& value) noexcept {
            HaylenXrTrackingJoint result{};
            result.header.type = kType;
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
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_HAND_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.Hand";

        SessionClient::Handedness handedness{};
        float pinch{};
        SessionClient::Location aim{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingHand toC(const Hand& value) noexcept {
            HaylenXrTrackingHand result{};
            result.header.type = kType;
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

    // A joint of a body.
    struct BodyJoint {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_BODY_JOINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.BodyJoint";

        SessionClient::Location location{};
        float confidence{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingBodyJoint toC(const BodyJoint& value) noexcept {
            HaylenXrTrackingBodyJoint result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.location = SessionClient::Location::toC(value.location);
            result.confidence = value.confidence;
            return result;
        }
        [[nodiscard]] static BodyJoint fromC(const HaylenXrTrackingBodyJoint& value) noexcept {
            BodyJoint result;
            result.location = SessionClient::Location::fromC(value.location);
            result.confidence = value.confidence;
            result.next = value.header.next;
            return result;
        }
    };

    // A face that the runtime tracks.
    struct Face {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_FACE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.Face";

        SessionClient::Location location{};
        float upperConfidence{};
        float lowerConfidence{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingFace toC(const Face& value) noexcept {
            HaylenXrTrackingFace result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.location = SessionClient::Location::toC(value.location);
            result.upperConfidence = value.upperConfidence;
            result.lowerConfidence = value.lowerConfidence;
            return result;
        }
        [[nodiscard]] static Face fromC(const HaylenXrTrackingFace& value) noexcept {
            Face result;
            result.location = SessionClient::Location::fromC(value.location);
            result.upperConfidence = value.upperConfidence;
            result.lowerConfidence = value.lowerConfidence;
            result.next = value.header.next;
            return result;
        }
    };

    // A flat surface of the world around the person.
    struct Plane {
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_PLANE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.Plane";

        std::uint64_t id{};
        SessionClient::Pose pose{};
        TrackingClient::PlaneAlignment alignment{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingPlane toC(const Plane& value) noexcept {
            HaylenXrTrackingPlane result{};
            result.header.type = kType;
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
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_SCENE_MESH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.SceneMesh";

        std::uint64_t id{};
        SessionClient::Pose pose{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingSceneMesh toC(const SceneMesh& value) noexcept {
            HaylenXrTrackingSceneMesh result{};
            result.header.type = kType;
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
        static constexpr std::uint64_t kType = HAYLEN_XR_TRACKING_ANCHOR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Tracking.Anchor";

        std::uint64_t id{};
        SessionClient::Location location{};
        std::string_view persistentId{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrTrackingAnchor toC(const Anchor& value) noexcept {
            HaylenXrTrackingAnchor result{};
            result.header.type = kType;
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->setHand == nullptr) {
            return "the function \"setHand\"";
        }
        if (table->removeHand == nullptr) {
            return "the function \"removeHand\"";
        }
        if (table->setPlane == nullptr) {
            return "the function \"setPlane\"";
        }
        if (table->removePlane == nullptr) {
            return "the function \"removePlane\"";
        }
        if (table->setMesh == nullptr) {
            return "the function \"setMesh\"";
        }
        if (table->removeMesh == nullptr) {
            return "the function \"removeMesh\"";
        }
        if (table->setAnchor == nullptr) {
            return "the function \"setAnchor\"";
        }
        if (table->removeAnchor == nullptr) {
            return "the function \"removeAnchor\"";
        }
        if (table->setHits == nullptr) {
            return "the function \"setHits\"";
        }
        if (table->setCamera == nullptr) {
            return "the function \"setCamera\"";
        }
        if (table->setCameraPixels == nullptr) {
            return "the function \"setCameraPixels\"";
        }
        if (table->removeCamera == nullptr) {
            return "the function \"removeCamera\"";
        }
        if (table->setLight == nullptr) {
            return "the function \"setLight\"";
        }
        if (table->removeLight == nullptr) {
            return "the function \"removeLight\"";
        }
        if (table->setDepth == nullptr) {
            return "the function \"setDepth\"";
        }
        if (table->removeDepth == nullptr) {
            return "the function \"removeDepth\"";
        }
        if (table->setBody == nullptr) {
            return "the function \"setBody\"";
        }
        if (table->removeBody == nullptr) {
            return "the function \"removeBody\"";
        }
        if (table->setFace == nullptr) {
            return "the function \"setFace\"";
        }
        if (table->removeFace == nullptr) {
            return "the function \"removeFace\"";
        }
        return {};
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

    void setHits(std::uint64_t test, std::span<const HaylenXrTrackingHit> hits) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setHits(self, test, hits.data(), hits.size(), failure.getError());
        failure.check(code, kName, "setHits");
    }

    void setCamera(const TrackingClient::CameraImage& image, const haylen::gpu::PlatformFrame& frame, double timestamp, HaylenCallback released) const {
        const HaylenXrTrackingCameraImage imageValue = TrackingClient::CameraImage::toC(image);
        const HaylenGpuPlatformFrame frameValue = haylen::gpu::PlatformFrame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setCamera(self, &imageValue, &frameValue, timestamp, released, failure.getError());
        failure.check(code, kName, "setCamera");
    }

    void setCameraPixels(const TrackingClient::CameraImage& image, const TrackingClient::CameraPixels& pixels) const {
        const HaylenXrTrackingCameraImage imageValue = TrackingClient::CameraImage::toC(image);
        const HaylenXrTrackingCameraPixels pixelsValue = TrackingClient::CameraPixels::toC(pixels);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setCameraPixels(self, &imageValue, &pixelsValue, failure.getError());
        failure.check(code, kName, "setCameraPixels");
    }

    void removeCamera(std::uint32_t view) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeCamera(self, view, failure.getError());
        failure.check(code, kName, "removeCamera");
    }

    void setLight(const TrackingClient::Light& light, std::span<const HaylenVec3> harmonics) const {
        const HaylenXrTrackingLight lightValue = TrackingClient::Light::toC(light);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLight(self, &lightValue, harmonics.data(), harmonics.size(), failure.getError());
        failure.check(code, kName, "setLight");
    }

    void removeLight() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeLight(self, failure.getError());
        failure.check(code, kName, "removeLight");
    }

    void setDepth(const TrackingClient::Depth& depth) const {
        const HaylenXrTrackingDepth depthValue = TrackingClient::Depth::toC(depth);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setDepth(self, &depthValue, failure.getError());
        failure.check(code, kName, "setDepth");
    }

    void removeDepth(std::uint32_t view) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeDepth(self, view, failure.getError());
        failure.check(code, kName, "removeDepth");
    }

    void setBody(std::span<const HaylenXrTrackingBodyJoint> joints) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBody(self, joints.data(), joints.size(), failure.getError());
        failure.check(code, kName, "setBody");
    }

    void removeBody() const noexcept {
        table->removeBody(self);
    }

    void setFace(const TrackingClient::Face& face, std::span<const float> weights) const {
        const HaylenXrTrackingFace faceValue = TrackingClient::Face::toC(face);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setFace(self, &faceValue, weights.data(), weights.size(), failure.getError());
        failure.check(code, kName, "setFace");
    }

    void removeFace() const noexcept {
        table->removeFace(self);
    }

  private:
    const HaylenXrTrackingTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::TrackingClient::DepthUnit> : EnumTable<haylen::xr::TrackingClient::DepthUnit> {
    static constexpr std::array<Entry, 2> kNames{{{"millimeters", Value::Millimeters}, {"meters", Value::Meters}}};
};

template <> struct EnumNames<haylen::xr::TrackingClient::PlaneAlignment> : EnumTable<haylen::xr::TrackingClient::PlaneAlignment> {
    static constexpr std::array<Entry, 3> kNames{{{"horizontal", Value::Horizontal}, {"vertical", Value::Vertical}, {"arbitrary", Value::Arbitrary}}};
};

} // namespace haylen::core
