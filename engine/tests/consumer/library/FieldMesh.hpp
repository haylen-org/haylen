#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "haylen/2d/navigation/BakeSettings2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMesh2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace consumer_field_plugin {

// An open field, whose paths are straight lines that end at its border. Its count of polygons is the count of the fields that live, so an app reads from it whether the engine gave an earlier one back.
class FieldMesh final : public haylen::navigation2d::NavMesh2DProvider {
  public:
    FieldMesh(const haylen::navigation2d::BakeSettings2D& baked, std::shared_ptr<std::atomic<std::uint32_t>> count);
    ~FieldMesh() override;

    [[nodiscard]] haylen::navigation2d::NavMesh2DClient::Facts getFacts() noexcept override;
    void readAreas(HaylenSink areas) noexcept override;
    [[nodiscard]] haylen::navigation2d::NavMesh2DClient::Counts getCounts() noexcept override;
    [[nodiscard]] haylen::navigation2d::NavMesh2DClient::Location findNearest(haylen::math::Vec2 point, const haylen::navigation2d::NavMesh2DClient::Query& query) override;
    [[nodiscard]] haylen::navigation2d::NavMesh2DClient::PathFacts findPath(haylen::math::Vec2 start, haylen::math::Vec2 goal, const haylen::navigation2d::NavMesh2DClient::Query& query, HaylenSink points) override;
    void release() noexcept override;

  private:
    static constexpr haylen::math::Rect2D kField{-200.0F, -200.0F, 400.0F, 400.0F};

    haylen::navigation2d::BakeSettings2D settings;
    std::shared_ptr<std::atomic<std::uint32_t>> living;
};

} // namespace consumer_field_plugin
