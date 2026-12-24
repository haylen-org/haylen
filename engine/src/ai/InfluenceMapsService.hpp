#pragma once

#include <map>
#include <memory>

#include "haylen/ai/InfluenceMap.hpp"
#include "haylen/ai/InfluenceMapsProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ai {

// The provider of `haylen.ai.InfluenceMaps`, which keeps the influence maps of plugins by their handles. A map ends once it is released or its owner ends.
class InfluenceMapsService final : public InfluenceMapsProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const InfluenceMapsClient::Options& options) override;
    void release(HaylenHandle map) override;
    [[nodiscard]] float getCell(HaylenHandle map, std::int32_t column, std::int32_t row) override;
    void setCell(HaylenHandle map, std::int32_t column, std::int32_t row, float value) override;
    [[nodiscard]] float sample(HaylenHandle map, math::Vec2 position) override;
    void stamp(HaylenHandle map, math::Vec2 center, float strength, float radius, Falloff falloff) override;
    void propagate(HaylenHandle map, float decay, float momentum) override;
    void scale(HaylenHandle map, float factor) override;
    void addMap(HaylenHandle map, HaylenHandle other, float weight) override;
    void fill(HaylenHandle map, float value) override;
    [[nodiscard]] InfluenceMapsClient::Spot findHighest(HaylenHandle map, math::Vec2 center, float radius) override;
    [[nodiscard]] InfluenceMapsClient::Spot findLowest(HaylenHandle map, math::Vec2 center, float radius) override;

  private:
    // A map with the owner that ends it.
    struct Held {
        std::unique_ptr<InfluenceMap> map;
        core::Lifetime owner;
    };

    // Returns the map of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] InfluenceMap& find(HaylenHandle map);

    [[nodiscard]] static InfluenceMapsClient::Spot toSpot(const std::optional<InfluenceMap::Spot>& spot) noexcept;

    core::Engine* engine = nullptr;
    std::map<HaylenHandle, Held> maps;
    HaylenHandle next = 1;
};

} // namespace haylen::ai
