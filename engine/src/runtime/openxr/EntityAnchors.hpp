#pragma once

#include <openxr/openxr.h>

#include <cstdint>
#include <string>
#include <vector>

#include "gpu/openxr/Results.hpp"
#include "runtime/openxr/Anchors.hpp"

namespace haylen::platform::openxr {

// The anchors of `XR_EXT_spatial_anchor`, spatial entities of a spatial context that the runtime makes while the session starts. The anchors that the app adds before the context is ready wait where the app put them, and the runtime fixes them to the world once it is. A runtime that refuses the context, such as for an app that the person did not let read the scene around them, takes out the anchors that waited and refuses every later one, which the engine then keeps itself.
class EntityAnchors final : public Anchors {
  public:
    // Whether the runtime offers the anchors of spatial entities for the headset.
    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    EntityAnchors(const Instance& owner, XrSession made);
    ~EntityAnchors() override;

    EntityAnchors(const EntityAnchors&) = delete;
    EntityAnchors& operator=(const EntityAnchors&) = delete;

    [[nodiscard]] std::uint64_t add(const haylen::xr::SessionClient::Pose& pose, XrSpace base, XrTime time) override;
    void remove(std::uint64_t anchor) override;
    void publish(const haylen::xr::TrackingClient& tracking, XrSpace base, XrTime time) override;

  private:
    // One anchor with its entity, which it lacks while it waits for the context, and where it was last.
    struct Entry {
        std::uint64_t id = 0;
        XrSpatialEntityIdEXT entityId = XR_NULL_SPATIAL_ENTITY_ID_EXT;
        XrSpatialEntityEXT entity = XR_NULL_HANDLE;
        haylen::xr::SessionClient::Location location;
    };

    // The component of the spatial entities that holds the pose of an anchor.
    static constexpr XrSpatialComponentTypeEXT kComponent = XR_SPATIAL_COMPONENT_TYPE_ANCHOR_EXT;

    // No future, typed as a future, which is a pointer on some processors and a number on others.
    static constexpr XrFutureEXT kNoFuture = XR_NULL_FUTURE_EXT;

    template <typename T> void find(const char* name, T& function) const {
        gpu::openxr::Results::check(xrGetInstanceProcAddr(instance.get(), name, reinterpret_cast<PFN_xrVoidFunction*>(&function)), "find the functions of its anchors");
    }

    [[nodiscard]] bool finishContext(const haylen::xr::TrackingClient& tracking);
    void fix(Entry& entry, XrSpace base, XrTime time);
    void locate(const haylen::xr::TrackingClient& tracking, XrSpace base, XrTime time);

    const Instance& instance;
    XrSession session;
    PFN_xrPollFutureEXT pollFuture = nullptr;
    PFN_xrCancelFutureEXT cancelFuture = nullptr;
    PFN_xrCreateSpatialContextAsyncEXT createContext = nullptr;
    PFN_xrCreateSpatialContextCompleteEXT completeContext = nullptr;
    PFN_xrDestroySpatialContextEXT destroyContext = nullptr;
    PFN_xrCreateSpatialAnchorEXT createAnchor = nullptr;
    PFN_xrDestroySpatialEntityEXT destroyEntity = nullptr;
    PFN_xrCreateSpatialUpdateSnapshotEXT createSnapshot = nullptr;
    PFN_xrDestroySpatialSnapshotEXT destroySnapshot = nullptr;
    PFN_xrQuerySpatialComponentDataEXT queryComponents = nullptr;
    XrFutureEXT future = kNoFuture;
    XrSpatialContextEXT context = XR_NULL_HANDLE;
    std::string refusal;
    std::vector<Entry> entries;
    std::vector<XrSpatialEntityEXT> entities;
    std::vector<XrSpatialEntityIdEXT> foundIds;
    std::vector<XrSpatialEntityTrackingStateEXT> foundStates;
    std::vector<XrPosef> foundPoses;
    std::uint64_t nextAnchor = 1;
};

} // namespace haylen::platform::openxr
