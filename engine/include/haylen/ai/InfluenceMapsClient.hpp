// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `302f2eded98eac066c551ed97ee489f14da95b93e8f1ec05302d47e1d7d2593d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/ai/Falloff.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ai {

// The client of the service `haylen.ai.InfluenceMaps`, which calls the table of its provider. The influence maps of plugins, grids of influence over the world, such as the threat of enemies or the pull of resources, each kept until it is released or its owner ends. The cell of the column `c` and the row `r` covers the square from `origin + (c, r) * cellSize`.
class InfluenceMapsClient final {
  public:
    // The grid of a map, of at most 16777216 cells.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_AI_INFLUENCE_MAPS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.InfluenceMaps.Options";

        std::int32_t columns{};
        std::int32_t rows{};
        float cellSize{};
        haylen::math::Vec2 origin{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiInfluenceMapsOptions toC(const Options& value) noexcept {
            HaylenAiInfluenceMapsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.columns = value.columns;
            result.rows = value.rows;
            result.cellSize = value.cellSize;
            result.origin = haylen::core::ContractValues::toC(value.origin);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAiInfluenceMapsOptions& value) noexcept {
            Options result;
            result.columns = value.columns;
            result.rows = value.rows;
            result.cellSize = value.cellSize;
            result.origin = haylen::core::ContractValues::fromC(value.origin);
            result.next = value.header.next;
            return result;
        }
    };

    // The value of a cell at its center.
    struct Spot {
        static constexpr std::uint64_t kType = HAYLEN_AI_INFLUENCE_MAPS_SPOT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.InfluenceMaps.Spot";

        bool found{};
        haylen::math::Vec2 position{};
        float value{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiInfluenceMapsSpot toC(const Spot& value) noexcept {
            HaylenAiInfluenceMapsSpot result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.value = value.value;
            return result;
        }
        [[nodiscard]] static Spot fromC(const HaylenAiInfluenceMapsSpot& value) noexcept {
            Spot result;
            result.found = value.found;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.value = value.value;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ai.InfluenceMaps";

    InfluenceMapsClient() = default;
    explicit InfluenceMapsClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiInfluenceMapsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const InfluenceMapsClient::Options& options) const {
        const HaylenAiInfluenceMapsOptions optionsValue = InfluenceMapsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle map) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, map, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] float getCell(HaylenHandle map, std::int32_t column, std::int32_t row) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCell(self, map, column, row, &result, failure.getError());
        failure.check(code, kName, "getCell");
        return result;
    }

    void setCell(HaylenHandle map, std::int32_t column, std::int32_t row, float value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setCell(self, map, column, row, value, failure.getError());
        failure.check(code, kName, "setCell");
    }

    [[nodiscard]] float sample(HaylenHandle map, haylen::math::Vec2 position) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->sample(self, map, haylen::core::ContractValues::toC(position), &result, failure.getError());
        failure.check(code, kName, "sample");
        return result;
    }

    void stamp(HaylenHandle map, haylen::math::Vec2 center, float strength, float radius, Falloff falloff) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->stamp(self, map, haylen::core::ContractValues::toC(center), strength, radius, static_cast<std::uint32_t>(falloff), failure.getError());
        failure.check(code, kName, "stamp");
    }

    void propagate(HaylenHandle map, float decay, float momentum) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->propagate(self, map, decay, momentum, failure.getError());
        failure.check(code, kName, "propagate");
    }

    void scale(HaylenHandle map, float factor) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->scale(self, map, factor, failure.getError());
        failure.check(code, kName, "scale");
    }

    void addMap(HaylenHandle map, HaylenHandle other, float weight) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addMap(self, map, other, weight, failure.getError());
        failure.check(code, kName, "addMap");
    }

    void fill(HaylenHandle map, float value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fill(self, map, value, failure.getError());
        failure.check(code, kName, "fill");
    }

    [[nodiscard]] InfluenceMapsClient::Spot findHighest(HaylenHandle map, haylen::math::Vec2 center, float radius) const {
        HaylenAiInfluenceMapsSpot result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findHighest(self, map, haylen::core::ContractValues::toC(center), radius, &result, failure.getError());
        failure.check(code, kName, "findHighest");
        return InfluenceMapsClient::Spot::fromC(result);
    }

    [[nodiscard]] InfluenceMapsClient::Spot findLowest(HaylenHandle map, haylen::math::Vec2 center, float radius) const {
        HaylenAiInfluenceMapsSpot result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findLowest(self, map, haylen::core::ContractValues::toC(center), radius, &result, failure.getError());
        failure.check(code, kName, "findLowest");
        return InfluenceMapsClient::Spot::fromC(result);
    }

  private:
    const HaylenAiInfluenceMapsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
