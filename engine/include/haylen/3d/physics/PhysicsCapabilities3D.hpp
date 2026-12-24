// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `76ebe9026deda42e278af6068a6f68d412c8b21577bca5818b3d642ed52ac5d9`.
#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"

namespace haylen::physics3d {

// What a backend of 3D physics offers besides the bodies, their steps and their events, which every backend simulates. An app that asks for a capability that its backend does not name gets the error `unsupported`.
struct PhysicsCapabilities3D {
    bool joints{};
    bool jointDrives{};
    bool articulations{};
    bool ignoredPairs{};
    bool rayQueries{};
    bool shapeQueries{};
    bool contactFilter{};
    bool characters{};
    bool rigidCharacters{};
    bool wheeledVehicles{};
    bool trackedVehicles{};
    bool softBodies{};
    bool buoyancy{};
    bool snapshots{};
    bool mutableCompounds{};
    bool motionLocks{};
    bool motionQuality{};
    bool combineRules{};
    bool originShift{};
    bool debugDrawing{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPhysics3DPhysicsCapabilities3D toC(const PhysicsCapabilities3D& value) noexcept {
        HaylenPhysics3DPhysicsCapabilities3D result{};
        result.header.type = HAYLEN_PHYSICS3D_PHYSICS_CAPABILITIES3D_TYPE;
        result.header.next = value.next;
        result.joints = value.joints;
        result.jointDrives = value.jointDrives;
        result.articulations = value.articulations;
        result.ignoredPairs = value.ignoredPairs;
        result.rayQueries = value.rayQueries;
        result.shapeQueries = value.shapeQueries;
        result.contactFilter = value.contactFilter;
        result.characters = value.characters;
        result.rigidCharacters = value.rigidCharacters;
        result.wheeledVehicles = value.wheeledVehicles;
        result.trackedVehicles = value.trackedVehicles;
        result.softBodies = value.softBodies;
        result.buoyancy = value.buoyancy;
        result.snapshots = value.snapshots;
        result.mutableCompounds = value.mutableCompounds;
        result.motionLocks = value.motionLocks;
        result.motionQuality = value.motionQuality;
        result.combineRules = value.combineRules;
        result.originShift = value.originShift;
        result.debugDrawing = value.debugDrawing;
        return result;
    }
    [[nodiscard]] static PhysicsCapabilities3D fromC(const HaylenPhysics3DPhysicsCapabilities3D& value) noexcept {
        PhysicsCapabilities3D result;
        result.joints = value.joints;
        result.jointDrives = value.jointDrives;
        result.articulations = value.articulations;
        result.ignoredPairs = value.ignoredPairs;
        result.rayQueries = value.rayQueries;
        result.shapeQueries = value.shapeQueries;
        result.contactFilter = value.contactFilter;
        result.characters = value.characters;
        result.rigidCharacters = value.rigidCharacters;
        result.wheeledVehicles = value.wheeledVehicles;
        result.trackedVehicles = value.trackedVehicles;
        result.softBodies = value.softBodies;
        result.buoyancy = value.buoyancy;
        result.snapshots = value.snapshots;
        result.mutableCompounds = value.mutableCompounds;
        result.motionLocks = value.motionLocks;
        result.motionQuality = value.motionQuality;
        result.combineRules = value.combineRules;
        result.originShift = value.originShift;
        result.debugDrawing = value.debugDrawing;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::physics3d
