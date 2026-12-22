// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `47eacd4161ccdbbf1532ecbd9df9edca24275790623f82a6a8df87e720a30b6a`.
#pragma once

#include <cstdint>

#include "haylen/3d/navigation/Partition3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::navigation3d {

// How a mesh bakes, which the engine checked, in meters and radians.
struct BakeSettings3D {
    float cellSize{};
    float cellHeight{};
    float agentHeight{};
    float agentRadius{};
    float agentMaxClimb{};
    float agentMaxSlope{};
    float regionMinArea{};
    float regionMergeArea{};
    float edgeMaxLength{};
    float edgeMaxError{};
    std::uint32_t polygonMaxVertices{};
    float detailSampleDistance{};
    float detailSampleMaxError{};
    Partition3D partition{};
    float tileSize{};
    bool filterLowObstacles{};
    bool filterLedges{};
    bool filterLowCeilings{};
    bool obstacles{};
    std::uint32_t maxObstacles{};
    bool hasBounds{};
    haylen::math::Box3D bounds{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation3DBakeSettings3D toC(const BakeSettings3D& value) noexcept {
        HaylenNavigation3DBakeSettings3D result{};
        result.header.type = HAYLEN_NAVIGATION3D_BAKE_SETTINGS3D_TYPE;
        result.header.next = value.next;
        result.cellSize = value.cellSize;
        result.cellHeight = value.cellHeight;
        result.agentHeight = value.agentHeight;
        result.agentRadius = value.agentRadius;
        result.agentMaxClimb = value.agentMaxClimb;
        result.agentMaxSlope = value.agentMaxSlope;
        result.regionMinArea = value.regionMinArea;
        result.regionMergeArea = value.regionMergeArea;
        result.edgeMaxLength = value.edgeMaxLength;
        result.edgeMaxError = value.edgeMaxError;
        result.polygonMaxVertices = value.polygonMaxVertices;
        result.detailSampleDistance = value.detailSampleDistance;
        result.detailSampleMaxError = value.detailSampleMaxError;
        result.partition = static_cast<std::uint32_t>(value.partition);
        result.tileSize = value.tileSize;
        result.filterLowObstacles = value.filterLowObstacles;
        result.filterLedges = value.filterLedges;
        result.filterLowCeilings = value.filterLowCeilings;
        result.obstacles = value.obstacles;
        result.maxObstacles = value.maxObstacles;
        result.hasBounds = value.hasBounds;
        result.bounds = haylen::core::ContractValues::toC(value.bounds);
        return result;
    }
    [[nodiscard]] static BakeSettings3D fromC(const HaylenNavigation3DBakeSettings3D& value) noexcept {
        BakeSettings3D result;
        result.cellSize = value.cellSize;
        result.cellHeight = value.cellHeight;
        result.agentHeight = value.agentHeight;
        result.agentRadius = value.agentRadius;
        result.agentMaxClimb = value.agentMaxClimb;
        result.agentMaxSlope = value.agentMaxSlope;
        result.regionMinArea = value.regionMinArea;
        result.regionMergeArea = value.regionMergeArea;
        result.edgeMaxLength = value.edgeMaxLength;
        result.edgeMaxError = value.edgeMaxError;
        result.polygonMaxVertices = value.polygonMaxVertices;
        result.detailSampleDistance = value.detailSampleDistance;
        result.detailSampleMaxError = value.detailSampleMaxError;
        result.partition = static_cast<Partition3D>(value.partition);
        result.tileSize = value.tileSize;
        result.filterLowObstacles = value.filterLowObstacles;
        result.filterLedges = value.filterLedges;
        result.filterLowCeilings = value.filterLowCeilings;
        result.obstacles = value.obstacles;
        result.maxObstacles = value.maxObstacles;
        result.hasBounds = value.hasBounds;
        result.bounds = haylen::core::ContractValues::fromC(value.bounds);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation3d
