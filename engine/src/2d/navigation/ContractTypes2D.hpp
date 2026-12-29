#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include "haylen/2d/navigation/AreaCosts2D.hpp"
#include "haylen/2d/navigation/BakeSettings2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/Link2D.hpp"
#include "haylen/2d/navigation/NavGeometry2D.hpp"
#include "haylen/2d/navigation/NavLink2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/2d/navigation/NavObstacle2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::navigation2d {

// The conversions between the values of 2D navigation and the values that cross `haylen.navigation2d`, for the backends, meshes and crowds of plugins and for the parts of the engine that plugins wrap.
class ContractTypes2D final {
  public:
    // The lists of geometry that cross the contract, which stay alive while the geometry crosses.
    struct GeometryLists {
        std::vector<HaylenString> areas;
        std::vector<float> points;
        std::vector<std::uint32_t> polygons;
        std::vector<std::uint32_t> polygonAreas;
        std::vector<HaylenNavigation2DLink2D> links;
    };

    // A plain number of the contract leaves a choice to the engine with 0.
    [[nodiscard]] static constexpr std::optional<float> toChosen(float value) noexcept {
        return value != 0.0F ? std::optional(value) : std::nullopt;
    }

    template <typename To, typename From> [[nodiscard]] static constexpr To toEnum(From value) noexcept {
        return static_cast<To>(static_cast<std::underlying_type_t<From>>(value));
    }

    // Writes one item into a sink of the contract.
    template <typename Item> static void write(HaylenSink sink, const Item& item) {
        const auto converted = Item::toC(item);
        sink.write(sink.user, &converted);
    }

    // Returns a sink that keeps every item, whose fields hold no view into the memory of the writer.
    template <typename Item> [[nodiscard]] static HaylenSink keepIn(std::vector<Item>& list) noexcept {
        return {.write = &ContractTypes2D::keep<Item>, .user = &list};
    }

    [[nodiscard]] static HaylenSink appendBytesTo(std::vector<std::uint8_t>& bytes) noexcept;
    [[nodiscard]] static HaylenSink appendAreasTo(std::vector<std::string>& areas) noexcept;
    [[nodiscard]] static HaylenSink appendPointsTo(NavMesh2D::Path& path) noexcept;
    [[nodiscard]] static HaylenSink appendTrianglesTo(NavMesh2D::Triangles& triangles) noexcept;

    [[nodiscard]] static BakeSettings2D toContract(const NavMeshSettings2D& value) noexcept;
    [[nodiscard]] static NavMeshSettings2D fromContract(const BakeSettings2D& value) noexcept;

    // The filter of the contract looks at the costs of the filter, which outlives it.
    [[nodiscard]] static AreaCosts2D toContract(const NavQueryFilter2D& value) noexcept;
    [[nodiscard]] static NavMesh2DClient::Query toContract(const NavMesh2D::QueryOptions& value) noexcept;

    // Throws `std::invalid_argument` for costs that no filter takes.
    [[nodiscard]] static NavQueryFilter2D fromContract(const AreaCosts2D& value);

    // The options look at the filter, which the caller keeps while it uses them.
    [[nodiscard]] static NavMesh2D::QueryOptions fromContract(const NavMesh2DClient::Query& value, const NavQueryFilter2D& filter) noexcept;

    // The link of the contract looks at the area of the link, which outlives it.
    [[nodiscard]] static Link2D toContract(const NavLink2D& value) noexcept;
    [[nodiscard]] static NavLink2D fromContract(const Link2D& value);

    // The obstacle of the contract looks at the points of the list, which outlives it.
    [[nodiscard]] static NavMesh2DClient::Obstacle toContract(const NavObstacle2D& value, std::vector<float>& points);

    // Throws `std::invalid_argument` for points that are not two numbers each.
    [[nodiscard]] static NavObstacle2D fromContract(const NavMesh2DClient::Obstacle& value);

    [[nodiscard]] static NavMesh2DClient::Location toContract(const std::optional<NavMesh2D::Location>& value) noexcept;

    // Throws `std::runtime_error` for a location in an area past the last area of a mesh.
    [[nodiscard]] static std::optional<NavMesh2D::Location> fromContract(const NavMesh2DClient::Location& value);

    // The geometry of the contract looks at the geometry and at the lists, which outlive it.
    [[nodiscard]] static NavGeometry2D toContract(const SourceGeometry2D& value, GeometryLists& lists);

    // Throws `std::invalid_argument` for lists that do not fit together.
    [[nodiscard]] static std::shared_ptr<const SourceGeometry2D> fromContract(const NavGeometry2D& value);

    [[nodiscard]] static Crowd2DClient::Options toContract(const Crowd2D::Options& value) noexcept;
    [[nodiscard]] static Crowd2D::Options fromContract(const Crowd2DClient::Options& value) noexcept;
    [[nodiscard]] static Crowd2DClient::Agent toContract(const Crowd2D::AgentOptions& value) noexcept;
    [[nodiscard]] static Crowd2D::AgentOptions fromContract(const Crowd2DClient::Agent& value) noexcept;
    [[nodiscard]] static Crowd2DClient::LinkEntry toContract(const Crowd2D::LinkEntry& value) noexcept;
    [[nodiscard]] static Crowd2D::LinkEntry fromContract(const Crowd2DClient::LinkEntry& value) noexcept;

  private:
    // The filter of the queries that name none.
    static const NavQueryFilter2D kDefaultFilter;

    template <typename Item> static void keep(void* user, const void* item) noexcept {
        // clang-format off
        platform::BoundaryGuard::run(__func__, [user, item] {
            static_cast<std::vector<Item>*>(user)->push_back(core::ContractStruct::read<Item>(item));
        });
        // clang-format on
    }

    static void appendBytes(void* user, const void* item) noexcept;
    static void appendArea(void* user, const void* item) noexcept;
    static void appendPoint(void* user, const void* item) noexcept;
    static void appendTriangle(void* user, const void* item) noexcept;
};

} // namespace haylen::navigation2d
