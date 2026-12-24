// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `14e3737e805af07c4664a3bfa97a5f3daaf20b3cbcfb27ecda21c654103120ad`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::xr {

// The base of an implementation of `haylen.xr.Tracking`, whose object fills the table of the contract with the functions of the class.
class TrackingProvider {
  public:
    virtual ~TrackingProvider() = default;

    TrackingProvider(const TrackingProvider&) = delete;
    TrackingProvider& operator=(const TrackingProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TrackingClient getClient() noexcept {
        return TrackingClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TrackingProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TrackingProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void setHand(const TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints) = 0;
    virtual void removeHand(SessionClient::Handedness handedness) noexcept = 0;
    virtual void setPlane(const TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon) = 0;
    virtual void removePlane(std::uint64_t id) = 0;
    virtual void setMesh(const TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const uint32_t> indices) = 0;
    virtual void removeMesh(std::uint64_t id) = 0;
    virtual void setAnchor(const TrackingClient::Anchor& anchor) = 0;
    virtual void removeAnchor(std::uint64_t id) = 0;
    virtual void setHits(std::uint64_t test, std::span<const HaylenXrTrackingHit> hits) = 0;
    virtual void setCamera(const TrackingClient::CameraImage& image, const haylen::gpu::PlatformFrame& frame, double timestamp, HaylenCallback released) = 0;
    virtual void setCameraPixels(const TrackingClient::CameraImage& image, const TrackingClient::CameraPixels& pixels) = 0;
    virtual void removeCamera(std::uint32_t view) = 0;
    virtual void setLight(const TrackingClient::Light& light, std::span<const HaylenVec3> harmonics) = 0;
    virtual void removeLight() = 0;
    virtual void setDepth(const TrackingClient::Depth& depth) = 0;
    virtual void removeDepth(std::uint32_t view) = 0;
    virtual void setBody(std::span<const HaylenXrTrackingBodyJoint> joints) = 0;
    virtual void removeBody() noexcept = 0;
    virtual void setFace(const TrackingClient::Face& face, std::span<const float> weights) = 0;
    virtual void removeFace() noexcept = 0;

  protected:
    TrackingProvider() = default;

  private:
    static HaylenResult setHandEntry(void* self, const HaylenXrTrackingHand* hand, const HaylenXrTrackingJoint* joints, size_t jointsCount, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setHand", {{hand == nullptr ? nullptr : &hand->header, HAYLEN_XR_TRACKING_HAND_TYPE, "haylen.xr.Tracking.Hand"}}}, [&] {
            haylen::core::ContractChain::requireKnown(hand->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setHand");
            static_cast<TrackingProvider*>(self)->setHand(TrackingClient::Hand::fromC(*hand), jointsCount == 0 ? std::span<const HaylenXrTrackingJoint>() : std::span<const HaylenXrTrackingJoint>(joints, jointsCount));
        });
        // clang-format on
    }

    static void removeHandEntry(void* self, uint32_t handedness) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "removeHand", {}}, [&]() noexcept { static_cast<TrackingProvider*>(self)->removeHand(static_cast<SessionClient::Handedness>(handedness)); });
    }

    static HaylenResult setPlaneEntry(void* self, const HaylenXrTrackingPlane* plane, const HaylenVec2* polygon, size_t polygonCount, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setPlane", {{plane == nullptr ? nullptr : &plane->header, HAYLEN_XR_TRACKING_PLANE_TYPE, "haylen.xr.Tracking.Plane"}}}, [&] {
            haylen::core::ContractChain::requireKnown(plane->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setPlane");
            static_cast<TrackingProvider*>(self)->setPlane(TrackingClient::Plane::fromC(*plane), polygonCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(polygon, polygonCount));
        });
        // clang-format on
    }

    static HaylenResult removePlaneEntry(void* self, uint64_t id, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "removePlane", {}}, [&] { static_cast<TrackingProvider*>(self)->removePlane(id); });
    }

    static HaylenResult setMeshEntry(void* self, const HaylenXrTrackingSceneMesh* mesh, const HaylenVec3* vertices, size_t verticesCount, const uint32_t* indices, size_t indicesCount, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setMesh", {{mesh == nullptr ? nullptr : &mesh->header, HAYLEN_XR_TRACKING_SCENE_MESH_TYPE, "haylen.xr.Tracking.SceneMesh"}}}, [&] {
            haylen::core::ContractChain::requireKnown(mesh->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setMesh");
            static_cast<TrackingProvider*>(self)->setMesh(TrackingClient::SceneMesh::fromC(*mesh), verticesCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(vertices, verticesCount), indicesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(indices, indicesCount));
        });
        // clang-format on
    }

    static HaylenResult removeMeshEntry(void* self, uint64_t id, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "removeMesh", {}}, [&] { static_cast<TrackingProvider*>(self)->removeMesh(id); });
    }

    static HaylenResult setAnchorEntry(void* self, const HaylenXrTrackingAnchor* anchor, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setAnchor", {{anchor == nullptr ? nullptr : &anchor->header, HAYLEN_XR_TRACKING_ANCHOR_TYPE, "haylen.xr.Tracking.Anchor"}}}, [&] {
            haylen::core::ContractChain::requireKnown(anchor->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setAnchor");
            static_cast<TrackingProvider*>(self)->setAnchor(TrackingClient::Anchor::fromC(*anchor));
        });
        // clang-format on
    }

    static HaylenResult removeAnchorEntry(void* self, uint64_t id, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "removeAnchor", {}}, [&] { static_cast<TrackingProvider*>(self)->removeAnchor(id); });
    }

    static HaylenResult setHitsEntry(void* self, uint64_t test, const HaylenXrTrackingHit* hits, size_t hitsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setHits", {}}, [&] { static_cast<TrackingProvider*>(self)->setHits(test, hitsCount == 0 ? std::span<const HaylenXrTrackingHit>() : std::span<const HaylenXrTrackingHit>(hits, hitsCount)); });
    }

    static HaylenResult setCameraEntry(void* self, const HaylenXrTrackingCameraImage* image, const HaylenGpuPlatformFrame* frame, double timestamp, HaylenCallback released, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setCamera", {{image == nullptr ? nullptr : &image->header, HAYLEN_XR_TRACKING_CAMERA_IMAGE_TYPE, "haylen.xr.Tracking.CameraImage"}, {frame == nullptr ? nullptr : &frame->header, HAYLEN_GPU_PLATFORM_FRAME_TYPE, "haylen.gpu.PlatformFrame"}}}, [&]() noexcept {
            if (image != nullptr && image->header.type == HAYLEN_XR_TRACKING_CAMERA_IMAGE_TYPE) {
                static_cast<TrackingProvider*>(self)->releaseChain(image->header.next);
            }
            if (frame != nullptr && frame->header.type == HAYLEN_GPU_PLATFORM_FRAME_TYPE) {
                static_cast<TrackingProvider*>(self)->releaseChain(frame->header.next);
            }
            haylen::core::ContractArguments::release(released);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(image->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setCamera");
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setCamera");
            const auto imageValue = TrackingClient::CameraImage::fromC(*image);
            const auto frameValue = haylen::gpu::PlatformFrame::fromC(*frame);
            handed.pass();
            static_cast<TrackingProvider*>(self)->setCamera(imageValue, frameValue, timestamp, released);
        });
        // clang-format on
    }

    static HaylenResult setCameraPixelsEntry(void* self, const HaylenXrTrackingCameraImage* image, const HaylenXrTrackingCameraPixels* pixels, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setCameraPixels", {{image == nullptr ? nullptr : &image->header, HAYLEN_XR_TRACKING_CAMERA_IMAGE_TYPE, "haylen.xr.Tracking.CameraImage"}, {pixels == nullptr ? nullptr : &pixels->header, HAYLEN_XR_TRACKING_CAMERA_PIXELS_TYPE, "haylen.xr.Tracking.CameraPixels"}}}, [&] {
            haylen::core::ContractChain::requireKnown(image->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setCameraPixels");
            haylen::core::ContractChain::requireKnown(pixels->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setCameraPixels");
            static_cast<TrackingProvider*>(self)->setCameraPixels(TrackingClient::CameraImage::fromC(*image), TrackingClient::CameraPixels::fromC(*pixels));
        });
        // clang-format on
    }

    static HaylenResult removeCameraEntry(void* self, uint32_t view, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "removeCamera", {}}, [&] { static_cast<TrackingProvider*>(self)->removeCamera(view); });
    }

    static HaylenResult setLightEntry(void* self, const HaylenXrTrackingLight* light, const HaylenVec3* harmonics, size_t harmonicsCount, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setLight", {{light == nullptr ? nullptr : &light->header, HAYLEN_XR_TRACKING_LIGHT_TYPE, "haylen.xr.Tracking.Light"}}}, [&] {
            haylen::core::ContractChain::requireKnown(light->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setLight");
            static_cast<TrackingProvider*>(self)->setLight(TrackingClient::Light::fromC(*light), harmonicsCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(harmonics, harmonicsCount));
        });
        // clang-format on
    }

    static HaylenResult removeLightEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "removeLight", {}}, [&] { static_cast<TrackingProvider*>(self)->removeLight(); });
    }

    static HaylenResult setDepthEntry(void* self, const HaylenXrTrackingDepth* depth, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setDepth", {{depth == nullptr ? nullptr : &depth->header, HAYLEN_XR_TRACKING_DEPTH_TYPE, "haylen.xr.Tracking.Depth"}}}, [&] {
            haylen::core::ContractChain::requireKnown(depth->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setDepth");
            static_cast<TrackingProvider*>(self)->setDepth(TrackingClient::Depth::fromC(*depth));
        });
        // clang-format on
    }

    static HaylenResult removeDepthEntry(void* self, uint32_t view, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "removeDepth", {}}, [&] { static_cast<TrackingProvider*>(self)->removeDepth(view); });
    }

    static HaylenResult setBodyEntry(void* self, const HaylenXrTrackingBodyJoint* joints, size_t jointsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setBody", {}}, [&] { static_cast<TrackingProvider*>(self)->setBody(jointsCount == 0 ? std::span<const HaylenXrTrackingBodyJoint>() : std::span<const HaylenXrTrackingBodyJoint>(joints, jointsCount)); });
    }

    static void removeBodyEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "removeBody", {}}, [&]() noexcept { static_cast<TrackingProvider*>(self)->removeBody(); });
    }

    static HaylenResult setFaceEntry(void* self, const HaylenXrTrackingFace* face, const float* weights, size_t weightsCount, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "setFace", {{face == nullptr ? nullptr : &face->header, HAYLEN_XR_TRACKING_FACE_TYPE, "haylen.xr.Tracking.Face"}}}, [&] {
            haylen::core::ContractChain::requireKnown(face->header.next, static_cast<TrackingProvider*>(self)->getKnownChains(), TrackingClient::kName, "setFace");
            static_cast<TrackingProvider*>(self)->setFace(TrackingClient::Face::fromC(*face), weightsCount == 0 ? std::span<const float>() : std::span<const float>(weights, weightsCount));
        });
        // clang-format on
    }

    static void removeFaceEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TrackingClient::kName, "removeFace", {}}, [&]() noexcept { static_cast<TrackingProvider*>(self)->removeFace(); });
    }

    [[nodiscard]] static const HaylenXrTrackingTable& getTable() noexcept {
        static constexpr HaylenXrTrackingTable table{.setHand = &TrackingProvider::setHandEntry, .removeHand = &TrackingProvider::removeHandEntry, .setPlane = &TrackingProvider::setPlaneEntry, .removePlane = &TrackingProvider::removePlaneEntry, .setMesh = &TrackingProvider::setMeshEntry, .removeMesh = &TrackingProvider::removeMeshEntry, .setAnchor = &TrackingProvider::setAnchorEntry, .removeAnchor = &TrackingProvider::removeAnchorEntry, .setHits = &TrackingProvider::setHitsEntry, .setCamera = &TrackingProvider::setCameraEntry, .setCameraPixels = &TrackingProvider::setCameraPixelsEntry, .removeCamera = &TrackingProvider::removeCameraEntry, .setLight = &TrackingProvider::setLightEntry, .removeLight = &TrackingProvider::removeLightEntry, .setDepth = &TrackingProvider::setDepthEntry, .removeDepth = &TrackingProvider::removeDepthEntry, .setBody = &TrackingProvider::setBodyEntry, .removeBody = &TrackingProvider::removeBodyEntry, .setFace = &TrackingProvider::setFaceEntry, .removeFace = &TrackingProvider::removeFaceEntry};
        return table;
    }
};

} // namespace haylen::xr
