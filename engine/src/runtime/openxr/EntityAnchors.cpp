#include "runtime/openxr/EntityAnchors.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <span>
#include <string>
#include <utility>

#include "gpu/openxr/Results.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "runtime/openxr/Conversions.hpp"

namespace haylen::platform::openxr {

bool EntityAnchors::isOffered(const Instance& instance, XrSystemId system) {
    const bool extensions = instance.hasExtension(XR_EXT_FUTURE_EXTENSION_NAME) && instance.hasExtension(XR_EXT_SPATIAL_ENTITY_EXTENSION_NAME) && instance.hasExtension(XR_EXT_SPATIAL_ANCHOR_EXTENSION_NAME);
    if (!extensions) {
        return false;
    }

    PFN_xrEnumerateSpatialCapabilitiesEXT enumerate = nullptr;
    instance.findFunction("xrEnumerateSpatialCapabilitiesEXT", enumerate, "find the functions of its spatial entities");
    std::uint32_t count = 0;
    gpu::openxr::Results::check(enumerate(instance.get(), system, 0, &count, nullptr), "list what it tracks of the world");
    std::vector<XrSpatialCapabilityEXT> capabilities(count);
    gpu::openxr::Results::check(enumerate(instance.get(), system, count, &count, capabilities.data()), "list what it tracks of the world");
    return std::ranges::find(capabilities, XR_SPATIAL_CAPABILITY_ANCHOR_EXT) != capabilities.end();
}

// The runtime makes the spatial context while the session starts, so the anchors are ready by the time that the app adds them.
EntityAnchors::EntityAnchors(const Instance& owner, XrSession made) : instance(owner), session(made) {
    instance.findFunction("xrPollFutureEXT", pollFuture, "find the functions of its anchors");
    instance.findFunction("xrCancelFutureEXT", cancelFuture, "find the functions of its anchors");
    instance.findFunction("xrCreateSpatialContextAsyncEXT", createContext, "find the functions of its anchors");
    instance.findFunction("xrCreateSpatialContextCompleteEXT", completeContext, "find the functions of its anchors");
    instance.findFunction("xrDestroySpatialContextEXT", destroyContext, "find the functions of its anchors");
    instance.findFunction("xrCreateSpatialAnchorEXT", createAnchor, "find the functions of its anchors");
    instance.findFunction("xrDestroySpatialEntityEXT", destroyEntity, "find the functions of its anchors");
    instance.findFunction("xrCreateSpatialUpdateSnapshotEXT", createSnapshot, "find the functions of its anchors");
    instance.findFunction("xrDestroySpatialSnapshotEXT", destroySnapshot, "find the functions of its anchors");
    instance.findFunction("xrQuerySpatialComponentDataEXT", queryComponents, "find the functions of its anchors");

    const XrSpatialCapabilityConfigurationAnchorEXT anchors{.type = XR_TYPE_SPATIAL_CAPABILITY_CONFIGURATION_ANCHOR_EXT, .next = nullptr, .capability = XR_SPATIAL_CAPABILITY_ANCHOR_EXT, .enabledComponentCount = 1, .enabledComponents = &kComponent};
    const std::array<const XrSpatialCapabilityConfigurationBaseHeaderEXT*, 1> configurations{reinterpret_cast<const XrSpatialCapabilityConfigurationBaseHeaderEXT*>(&anchors)};
    const XrSpatialContextCreateInfoEXT info{.type = XR_TYPE_SPATIAL_CONTEXT_CREATE_INFO_EXT, .next = nullptr, .capabilityConfigCount = 1, .capabilityConfigs = configurations.data()};
    gpu::openxr::Results::check(createContext(session, &info, &future), "start its anchors");
}

EntityAnchors::~EntityAnchors() {
    if (future != kNoFuture) {
        const XrFutureCancelInfoEXT cancel{.type = XR_TYPE_FUTURE_CANCEL_INFO_EXT, .next = nullptr, .future = future};
        cancelFuture(instance.get(), &cancel);
    }

    for (const Entry& entry : entries) {
        if (entry.entity != XR_NULL_HANDLE) {
            destroyEntity(entry.entity);
        }
    }

    if (context != XR_NULL_HANDLE) {
        destroyContext(context);
    }
}

std::uint64_t EntityAnchors::add(const haylen::xr::SessionClient::Pose& pose, XrSpace base, XrTime time) {
    if (!refusal.empty()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, refusal);
    }

    Entry entry{.id = nextAnchor, .location = {.tracked = true, .pose = pose}};
    if (context != XR_NULL_HANDLE) {
        fix(entry, base, time);
    }

    entries.push_back(entry);
    return nextAnchor++;
}

void EntityAnchors::fix(Entry& entry, XrSpace base, XrTime time) {
    const XrSpatialAnchorCreateInfoEXT info{.type = XR_TYPE_SPATIAL_ANCHOR_CREATE_INFO_EXT, .next = nullptr, .baseSpace = base, .time = time, .pose = Conversions::toXrPose(entry.location.pose)};
    gpu::openxr::Results::check(createAnchor(context, &info, &entry.entityId, &entry.entity), "fix an anchor to the world");
}

void EntityAnchors::remove(std::uint64_t anchor) {
    const auto found = std::ranges::find(entries, anchor, &Entry::id);
    if (found == entries.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of OpenXR has no anchor " + std::to_string(anchor) + ".");
    }

    if (found->entity != XR_NULL_HANDLE) {
        destroyEntity(found->entity);
    }

    entries.erase(found);
}

// The anchors that waited for the context are fixed where the app put them in the space of the session, which stays still in the world.
void EntityAnchors::publish(const haylen::xr::TrackingClient& tracking, XrSpace base, XrTime time) {
    if (future != kNoFuture && !finishContext(tracking)) {
        return;
    }

    for (Entry& entry : entries) {
        if (entry.entity == XR_NULL_HANDLE) {
            fix(entry, base, time);
        }
    }

    if (!entries.empty()) {
        locate(tracking, base, time);
    }
}

// Answers whether the context is ready, and takes out the anchors that waited for a context that the runtime refused.
bool EntityAnchors::finishContext(const haylen::xr::TrackingClient& tracking) {
    const XrFuturePollInfoEXT poll{.type = XR_TYPE_FUTURE_POLL_INFO_EXT, .next = nullptr, .future = future};
    XrFuturePollResultEXT polled{.type = XR_TYPE_FUTURE_POLL_RESULT_EXT, .next = nullptr, .state = XR_FUTURE_STATE_PENDING_EXT};
    gpu::openxr::Results::check(pollFuture(instance.get(), &poll, &polled), "start its anchors");
    if (polled.state != XR_FUTURE_STATE_READY_EXT) {
        return false;
    }

    XrCreateSpatialContextCompletionEXT completion{.type = XR_TYPE_CREATE_SPATIAL_CONTEXT_COMPLETION_EXT, .next = nullptr, .futureResult = XR_SUCCESS, .spatialContext = XR_NULL_HANDLE};
    gpu::openxr::Results::check(completeContext(session, std::exchange(future, kNoFuture), &completion), "start its anchors");
    if (XR_SUCCEEDED(completion.futureResult)) {
        context = completion.spatialContext;
        return true;
    }

    const std::string runtime = "The OpenXR runtime \"" + instance.getRuntimeName() + "\"";
    refusal = completion.futureResult == XR_ERROR_PERMISSION_INSUFFICIENT ? runtime + " keeps anchors only for an app that the person let read the scene around them, which a plugin asks for, so the engine keeps the anchors where the app put them." : runtime + " could not start its anchors, with the error " + std::to_string(static_cast<int>(completion.futureResult)) + " of OpenXR, so the engine keeps the anchors where the app put them.";
    core::Log::warning("{}", refusal);
    for (const Entry& entry : entries) {
        tracking.removeAnchor(entry.id);
    }

    entries.clear();
    return false;
}

// The runtime tells where each anchor is through a snapshot of their entities, and an anchor that it stopped tracking for good leaves.
void EntityAnchors::locate(const haylen::xr::TrackingClient& tracking, XrSpace base, XrTime time) {
    entities.clear();
    std::ranges::transform(entries, std::back_inserter(entities), &Entry::entity);
    const XrSpatialUpdateSnapshotCreateInfoEXT snapshotInfo{
        .type = XR_TYPE_SPATIAL_UPDATE_SNAPSHOT_CREATE_INFO_EXT,
        .next = nullptr,
        .entityCount = static_cast<std::uint32_t>(entities.size()),
        .entities = entities.data(),
        .componentTypeCount = 1,
        .componentTypes = &kComponent,
        .baseSpace = base,
        .time = time,
    };
    XrSpatialSnapshotEXT snapshot = XR_NULL_HANDLE;
    gpu::openxr::Results::check(createSnapshot(context, &snapshotInfo, &snapshot), "locate its anchors");

    const auto capacity = static_cast<std::uint32_t>(entries.size());
    foundIds.assign(capacity, XR_NULL_SPATIAL_ENTITY_ID_EXT);
    foundStates.assign(capacity, XR_SPATIAL_ENTITY_TRACKING_STATE_STOPPED_EXT);
    foundPoses.assign(capacity, Conversions::kIdentity);
    XrSpatialComponentAnchorListEXT poses{.type = XR_TYPE_SPATIAL_COMPONENT_ANCHOR_LIST_EXT, .next = nullptr, .locationCount = capacity, .locations = foundPoses.data()};
    XrSpatialComponentDataQueryResultEXT result{
        .type = XR_TYPE_SPATIAL_COMPONENT_DATA_QUERY_RESULT_EXT,
        .next = &poses,
        .entityIdCapacityInput = capacity,
        .entityIdCountOutput = 0,
        .entityIds = foundIds.data(),
        .entityStateCapacityInput = capacity,
        .entityStateCountOutput = 0,
        .entityStates = foundStates.data(),
    };
    const XrSpatialComponentDataQueryConditionEXT condition{.type = XR_TYPE_SPATIAL_COMPONENT_DATA_QUERY_CONDITION_EXT, .next = nullptr, .componentTypeCount = 1, .componentTypes = &kComponent};
    const XrResult queried = queryComponents(snapshot, &condition, &result);
    destroySnapshot(snapshot);
    gpu::openxr::Results::check(queried, "locate its anchors");

    for (std::uint32_t index = 0; index < result.entityIdCountOutput; ++index) {
        const auto found = std::ranges::find(entries, foundIds[index], &Entry::entityId);
        if (found == entries.end()) {
            continue;
        }

        const XrSpatialEntityTrackingStateEXT state = foundStates[index];
        if (state == XR_SPATIAL_ENTITY_TRACKING_STATE_STOPPED_EXT) {
            tracking.removeAnchor(found->id);
            destroyEntity(found->entity);
            entries.erase(found);
            continue;
        }

        const bool tracked = state == XR_SPATIAL_ENTITY_TRACKING_STATE_TRACKING_EXT;
        found->location = {.tracked = tracked, .pose = tracked ? Conversions::toPose(foundPoses[index]) : found->location.pose};
        tracking.setAnchor({.id = found->id, .location = found->location});
    }
}

} // namespace haylen::platform::openxr
