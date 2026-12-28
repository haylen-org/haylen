// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `dc09561923af859121029a93bbefb7197faa3c54d35ff53fb0cd36b42c746140`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"

namespace haylen::physics3d {

// What a backend of 3D physics offers besides the bodies, their steps and their events, which every backend simulates. An app that asks for a capability that its backend does not name gets the error `unsupported`.
struct PhysicsCapabilities3D {
    static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_PHYSICS_CAPABILITIES3D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.physics3d.PhysicsCapabilities3D";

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
        result.header.type = kType;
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
