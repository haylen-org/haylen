#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include "haylen/3d/navigation/AreaCosts3D.hpp"
#include "haylen/3d/navigation/BakeSettings3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/Link3D.hpp"
#include "haylen/3d/navigation/NavGeometry3D.hpp"
#include "haylen/3d/navigation/NavLink3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/3d/navigation/NavObstacle3D.hpp"
#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::navigation3d {

// The conversions between the values of 3D navigation and the values that cross `haylen.navigation3d`, for the backends, meshes and crowds of plugins and for the parts of the engine that plugins wrap.
class ContractTypes3D final {
  public:
    // The lists of geometry that cross the contract, which stay alive while the geometry crosses.
    struct GeometryLists {
        std::vector<HaylenString> areas;
        std::vector<std::uint32_t> triangles;
        std::vector<std::uint32_t> triangleAreas;
        std::vector<HaylenNavigation3DAreaVolume3D> volumes;
        std::vector<HaylenNavigation3DLink3D> links;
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
        return {.write = &ContractTypes3D::keep<Item>, .user = &list};
    }

    [[nodiscard]] static HaylenSink appendBytesTo(std::vector<std::uint8_t>& bytes) noexcept;
    [[nodiscard]] static HaylenSink appendAreasTo(std::vector<std::string>& areas) noexcept;
    [[nodiscard]] static HaylenSink appendPointsTo(NavMesh3D::Path& path) noexcept;
    [[nodiscard]] static HaylenSink appendTrianglesTo(NavMesh3D::Triangles& triangles) noexcept;

    [[nodiscard]] static BakeSettings3D toContract(const NavMeshSettings3D& value) noexcept;
    [[nodiscard]] static NavMeshSettings3D fromContract(const BakeSettings3D& value) noexcept;

    // The filter of the contract looks at the costs of the filter, which outlives it.
    [[nodiscard]] static AreaCosts3D toContract(const NavQueryFilter3D& value) noexcept;
    [[nodiscard]] static NavMesh3DClient::Query toContract(const NavMesh3D::QueryOptions& value) noexcept;

    // Throws `std::invalid_argument` for costs that no filter takes.
    [[nodiscard]] static NavQueryFilter3D fromContract(const AreaCosts3D& value);

    // The options look at the filter, which the caller keeps while it uses them.
    [[nodiscard]] static NavMesh3D::QueryOptions fromContract(const NavMesh3DClient::Query& value, const NavQueryFilter3D& filter) noexcept;

    // The link of the contract looks at the area of the link, which outlives it.
    [[nodiscard]] static Link3D toContract(const NavLink3D& value) noexcept;
    [[nodiscard]] static NavLink3D fromContract(const Link3D& value);

    [[nodiscard]] static NavMesh3DClient::Obstacle toContract(const NavObstacle3D& value) noexcept;
    [[nodiscard]] static NavObstacle3D fromContract(const NavMesh3DClient::Obstacle& value) noexcept;

    [[nodiscard]] static NavMesh3DClient::Location toContract(const std::optional<NavMesh3D::Location>& value) noexcept;

    // Throws `std::runtime_error` for a location in an area past the last area of a mesh.
    [[nodiscard]] static std::optional<NavMesh3D::Location> fromContract(const NavMesh3DClient::Location& value);

    // The geometry of the contract looks at the geometry and at the lists, which outlive it.
    [[nodiscard]] static NavGeometry3D toContract(const SourceGeometry3D& value, GeometryLists& lists);

    // Throws `std::invalid_argument` for lists that do not fit together.
    [[nodiscard]] static std::shared_ptr<const SourceGeometry3D> fromContract(const NavGeometry3D& value);

    [[nodiscard]] static Crowd3DClient::Options toContract(const Crowd3D::Options& value) noexcept;
    [[nodiscard]] static Crowd3D::Options fromContract(const Crowd3DClient::Options& value) noexcept;
    [[nodiscard]] static Crowd3DClient::Agent toContract(const Crowd3D::AgentOptions& value) noexcept;
    [[nodiscard]] static Crowd3D::AgentOptions fromContract(const Crowd3DClient::Agent& value) noexcept;
    [[nodiscard]] static Crowd3DClient::LinkEntry toContract(const Crowd3D::LinkEntry& value) noexcept;
    [[nodiscard]] static Crowd3D::LinkEntry fromContract(const Crowd3DClient::LinkEntry& value) noexcept;

  private:
    // The filter of the queries that name none.
    static const NavQueryFilter3D kDefaultFilter;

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

} // namespace haylen::navigation3d
