// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `9bb0bf42eedc270f53865973cefa20febb19808f8738e02f23bc50c1ff80ff96`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"

namespace haylen::physics2d {

// What a backend of 2D physics offers besides the bodies, their steps and their events, which every backend simulates. An app that asks for a capability that its backend does not name gets the error `unsupported`.
struct PhysicsCapabilities2D {
    static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_PHYSICS_CAPABILITIES2D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.physics2d.PhysicsCapabilities2D";

    bool joints{};
    bool rayQueries{};
    bool shapeQueries{};
    bool contacts{};
    bool contactFilter{};
    bool shapeParts{};
    bool characters{};
    bool snapshots{};
    bool oneWayPlatforms{};
    bool motionLocks{};
    bool massSettings{};
    bool mutableCompounds{};
    bool debugDrawing{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPhysics2DPhysicsCapabilities2D toC(const PhysicsCapabilities2D& value) noexcept {
        HaylenPhysics2DPhysicsCapabilities2D result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.joints = value.joints;
        result.rayQueries = value.rayQueries;
        result.shapeQueries = value.shapeQueries;
        result.contacts = value.contacts;
        result.contactFilter = value.contactFilter;
        result.shapeParts = value.shapeParts;
        result.characters = value.characters;
        result.snapshots = value.snapshots;
        result.oneWayPlatforms = value.oneWayPlatforms;
        result.motionLocks = value.motionLocks;
        result.massSettings = value.massSettings;
        result.mutableCompounds = value.mutableCompounds;
        result.debugDrawing = value.debugDrawing;
        return result;
    }
    [[nodiscard]] static PhysicsCapabilities2D fromC(const HaylenPhysics2DPhysicsCapabilities2D& value) noexcept {
        PhysicsCapabilities2D result;
        result.joints = value.joints;
        result.rayQueries = value.rayQueries;
        result.shapeQueries = value.shapeQueries;
        result.contacts = value.contacts;
        result.contactFilter = value.contactFilter;
        result.shapeParts = value.shapeParts;
        result.characters = value.characters;
        result.snapshots = value.snapshots;
        result.oneWayPlatforms = value.oneWayPlatforms;
        result.motionLocks = value.motionLocks;
        result.massSettings = value.massSettings;
        result.mutableCompounds = value.mutableCompounds;
        result.debugDrawing = value.debugDrawing;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::physics2d
