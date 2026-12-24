// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `21bb737614001673cfc07d653db1c6b407dfd758c238ce79dc603aec277d17fe`.
#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"

namespace haylen::physics2d {

// What a backend of 2D physics offers besides the bodies, their steps and their events, which every backend simulates. An app that asks for a capability that its backend does not name gets the error `unsupported`.
struct PhysicsCapabilities2D {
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
        result.header.type = HAYLEN_PHYSICS2D_PHYSICS_CAPABILITIES2D_TYPE;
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
