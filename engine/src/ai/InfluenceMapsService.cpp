#include "ai/InfluenceMapsService.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"

namespace haylen::ai {

// The maps whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle InfluenceMapsService::create(HaylenOwner owner, const InfluenceMapsClient::Options& options) {
    std::erase_if(maps, [](const auto& entry) { return entry.second.owner.isEnded(); });
    std::unique_ptr<InfluenceMap> made;
    try {
        made = std::make_unique<InfluenceMap>(InfluenceMap::Options{.columns = options.columns, .rows = options.rows, .cellSize = options.cellSize, .origin = options.origin});
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    const HaylenHandle handle = next++;
    maps.emplace(handle, Held{.map = std::move(made), .owner = core::Owners(engine->getKernel()).toLifetime(owner)});
    return handle;
}

void InfluenceMapsService::release(HaylenHandle map) {
    static_cast<void>(find(map));
    maps.erase(map);
}

float InfluenceMapsService::getCell(HaylenHandle map, std::int32_t column, std::int32_t row) {
    const InfluenceMap& found = find(map);
    try {
        return found.get(column, row);
    } catch (const std::out_of_range& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void InfluenceMapsService::setCell(HaylenHandle map, std::int32_t column, std::int32_t row, float value) {
    InfluenceMap& found = find(map);
    try {
        found.set(column, row, value);
    } catch (const std::out_of_range& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

float InfluenceMapsService::sample(HaylenHandle map, math::Vec2 position) {
    return find(map).sample(position);
}

void InfluenceMapsService::stamp(HaylenHandle map, math::Vec2 center, float strength, float radius, Falloff falloff) {
    find(map).stamp(center, strength, radius, falloff);
}

void InfluenceMapsService::propagate(HaylenHandle map, float decay, float momentum) {
    find(map).propagate(decay, momentum);
}

void InfluenceMapsService::scale(HaylenHandle map, float factor) {
    find(map).scale(factor);
}

void InfluenceMapsService::addMap(HaylenHandle map, HaylenHandle other, float weight) {
    InfluenceMap& changed = find(map);
    const InfluenceMap& added = find(other);
    try {
        changed.add(added, weight);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void InfluenceMapsService::fill(HaylenHandle map, float value) {
    find(map).fill(value);
}

InfluenceMapsClient::Spot InfluenceMapsService::findHighest(HaylenHandle map, math::Vec2 center, float radius) {
    return toSpot(find(map).findHighest(center, radius));
}

InfluenceMapsClient::Spot InfluenceMapsService::findLowest(HaylenHandle map, math::Vec2 center, float radius) {
    return toSpot(find(map).findLowest(center, radius));
}

InfluenceMap& InfluenceMapsService::find(HaylenHandle map) {
    const auto found = maps.find(map);
    if (found == maps.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The influence map {} was released or its owner ended.", map));
    }

    return *found->second.map;
}

InfluenceMapsClient::Spot InfluenceMapsService::toSpot(const std::optional<InfluenceMap::Spot>& spot) noexcept {
    if (!spot) {
        return {};
    }

    return {.found = true, .position = spot->position, .value = spot->value, .next = nullptr};
}

} // namespace haylen::ai
