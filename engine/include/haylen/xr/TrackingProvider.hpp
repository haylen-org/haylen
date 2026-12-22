// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `34800fbd7c923b5a69fb8243570d23c6d53dd59c7b19c30fba862bc7d2a2c264`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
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

    virtual void setHand(const TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints) = 0;
    virtual void removeHand(SessionClient::Handedness handedness) noexcept = 0;
    virtual void setPlane(const TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon) = 0;
    virtual void removePlane(std::uint64_t id) = 0;
    virtual void setMesh(const TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const uint32_t> indices) = 0;
    virtual void removeMesh(std::uint64_t id) = 0;
    virtual void setAnchor(const TrackingClient::Anchor& anchor) = 0;
    virtual void removeAnchor(std::uint64_t id) = 0;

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

    [[nodiscard]] static const HaylenXrTrackingTable& getTable() noexcept {
        static constexpr HaylenXrTrackingTable table{.setHand = &TrackingProvider::setHandEntry, .removeHand = &TrackingProvider::removeHandEntry, .setPlane = &TrackingProvider::setPlaneEntry, .removePlane = &TrackingProvider::removePlaneEntry, .setMesh = &TrackingProvider::setMeshEntry, .removeMesh = &TrackingProvider::removeMeshEntry, .setAnchor = &TrackingProvider::setAnchorEntry, .removeAnchor = &TrackingProvider::removeAnchorEntry};
        return table;
    }
};

} // namespace haylen::xr
