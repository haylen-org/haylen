// The command "haylen engine contract" generates this file from `engine/contract/spatial2d.json`, and the digest of the rest of the file is `06720c73662be675f3df9ccc25d7ce5241d0aeb9af7a1bdb4b2ef6ac16a86606`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenSpatial2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::spatial2d {

// The client of the service `haylen.spatial2d.Indexes2D`, which calls the table of its provider. The spatial indexes of plugins, each one kept until it is released or its owner ends. The queries fill sinks from lists that each index keeps between calls, so queries that repeat allocate nothing.
class Indexes2DClient final {
  public:
    // The structure of an index.
    enum class Structure : std::uint32_t {
        AabbTree,
        HashGrid,
        KdTree,
        QuadTree,
    };

    // How an index is made.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_SPATIAL2D_INDEXES2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.spatial2d.Indexes2D.Options";

        Indexes2DClient::Structure structure{};
        float margin{};
        float cellSize{};
        haylen::math::Rect2D bounds{};
        std::uint32_t maxEntries{};
        std::uint32_t maxDepth{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenSpatial2DIndexes2DOptions toC(const Options& value) noexcept {
            HaylenSpatial2DIndexes2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.structure = static_cast<std::uint32_t>(value.structure);
            result.margin = value.margin;
            result.cellSize = value.cellSize;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.maxEntries = value.maxEntries;
            result.maxDepth = value.maxDepth;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenSpatial2DIndexes2DOptions& value) noexcept {
            Options result;
            result.structure = static_cast<Indexes2DClient::Structure>(value.structure);
            result.margin = value.margin;
            result.cellSize = value.cellSize;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.maxEntries = value.maxEntries;
            result.maxDepth = value.maxDepth;
            result.next = value.header.next;
            return result;
        }
    };

    // An entry that a query found.
    struct Entry {
        static constexpr std::uint64_t kType = HAYLEN_SPATIAL2D_INDEXES2D_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.spatial2d.Indexes2D.Entry";

        std::uint64_t id{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenSpatial2DIndexes2DEntry toC(const Entry& value) noexcept {
            HaylenSpatial2DIndexes2DEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            return result;
        }
        [[nodiscard]] static Entry fromC(const HaylenSpatial2DIndexes2DEntry& value) noexcept {
            Entry result;
            result.id = value.id;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a ray meets the bounds of an entry. Bounds are solid, so a ray that starts inside them hits at distance zero with a zero normal.
    struct Hit {
        static constexpr std::uint64_t kType = HAYLEN_SPATIAL2D_INDEXES2D_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.spatial2d.Indexes2D.Hit";

        std::uint64_t id{};
        haylen::math::Vec2 point{};
        haylen::math::Vec2 normal{};
        float distance{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenSpatial2DIndexes2DHit toC(const Hit& value) noexcept {
            HaylenSpatial2DIndexes2DHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.distance = value.distance;
            return result;
        }
        [[nodiscard]] static Hit fromC(const HaylenSpatial2DIndexes2DHit& value) noexcept {
            Hit result;
            result.id = value.id;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.distance = value.distance;
            result.next = value.header.next;
            return result;
        }
    };

    // An entry near a point.
    struct Neighbor {
        static constexpr std::uint64_t kType = HAYLEN_SPATIAL2D_INDEXES2D_NEIGHBOR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.spatial2d.Indexes2D.Neighbor";

        std::uint64_t id{};
        float distance{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenSpatial2DIndexes2DNeighbor toC(const Neighbor& value) noexcept {
            HaylenSpatial2DIndexes2DNeighbor result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.distance = value.distance;
            return result;
        }
        [[nodiscard]] static Neighbor fromC(const HaylenSpatial2DIndexes2DNeighbor& value) noexcept {
            Neighbor result;
            result.id = value.id;
            result.distance = value.distance;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.spatial2d.Indexes2D";

    Indexes2DClient() = default;
    explicit Indexes2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenSpatial2DIndexes2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Indexes2DClient::Options& options) const {
        const HaylenSpatial2DIndexes2DOptions optionsValue = Indexes2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle index) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, index, failure.getError());
        failure.check(code, kName, "release");
    }

    void set(HaylenHandle index, std::uint64_t id, haylen::math::Rect2D bounds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, index, id, haylen::core::ContractValues::toC(bounds), failure.getError());
        failure.check(code, kName, "set");
    }

    void setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenRect> bounds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setAll(self, index, ids.data(), ids.size(), bounds.data(), bounds.size(), failure.getError());
        failure.check(code, kName, "setAll");
    }

    void setCircle(HaylenHandle index, std::uint64_t id, haylen::math::Vec2 center, float radius) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setCircle(self, index, id, haylen::core::ContractValues::toC(center), radius, failure.getError());
        failure.check(code, kName, "setCircle");
    }

    [[nodiscard]] bool removeEntry(HaylenHandle index, std::uint64_t id) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeEntry(self, index, id, &result, failure.getError());
        failure.check(code, kName, "removeEntry");
        return result;
    }

    void clear(HaylenHandle index) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clear(self, index, failure.getError());
        failure.check(code, kName, "clear");
    }

    void build(HaylenHandle index) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->build(self, index, failure.getError());
        failure.check(code, kName, "build");
    }

    [[nodiscard]] std::uint64_t getCount(HaylenHandle index) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCount(self, index, &result, failure.getError());
        failure.check(code, kName, "getCount");
        return result;
    }

    void query(HaylenHandle index, haylen::math::Rect2D area, HaylenSink entries) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->query(self, index, haylen::core::ContractValues::toC(area), entries, failure.getError());
        failure.check(code, kName, "query");
    }

    void queryCircle(HaylenHandle index, haylen::math::Vec2 center, float radius, HaylenSink entries) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryCircle(self, index, haylen::core::ContractValues::toC(center), radius, entries, failure.getError());
        failure.check(code, kName, "queryCircle");
    }

    void queryPoint(HaylenHandle index, haylen::math::Vec2 point, HaylenSink entries) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryPoint(self, index, haylen::core::ContractValues::toC(point), entries, failure.getError());
        failure.check(code, kName, "queryPoint");
    }

    void raycast(HaylenHandle index, haylen::math::Vec2 from, haylen::math::Vec2 to, std::uint32_t limit, HaylenSink hits) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycast(self, index, haylen::core::ContractValues::toC(from), haylen::core::ContractValues::toC(to), limit, hits, failure.getError());
        failure.check(code, kName, "raycast");
    }

    void nearest(HaylenHandle index, haylen::math::Vec2 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->nearest(self, index, haylen::core::ContractValues::toC(point), count, maxDistance, neighbors, failure.getError());
        failure.check(code, kName, "nearest");
    }

  private:
    const HaylenSpatial2DIndexes2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::spatial2d

namespace haylen::core {

template <> struct EnumNames<haylen::spatial2d::Indexes2DClient::Structure> : EnumTable<haylen::spatial2d::Indexes2DClient::Structure> {
    static constexpr std::array<Entry, 4> kNames{{{"aabbTree", Value::AabbTree}, {"hashGrid", Value::HashGrid}, {"kdTree", Value::KdTree}, {"quadTree", Value::QuadTree}}};
};

} // namespace haylen::core
