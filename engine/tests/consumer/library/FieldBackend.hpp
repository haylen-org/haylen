#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/2d/navigation/Backend2DProvider.hpp"
#include "haylen/2d/navigation/BakeSettings2D.hpp"
#include "haylen/2d/navigation/NavGeometry2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"

namespace consumer_field_plugin {

// The backend `consumer-field` of 2D navigation, which bakes an open field from any geometry and offers nothing besides the paths over it.
class FieldBackend final : public haylen::navigation2d::Backend2DProvider {
  public:
    FieldBackend();

    [[nodiscard]] std::string_view getName() noexcept override;
    [[nodiscard]] haylen::navigation2d::NavigationCapabilities2D getCapabilities() noexcept override;
    [[nodiscard]] haylen::navigation2d::NavMesh2DClient bake(const haylen::navigation2d::NavGeometry2D& geometry, const haylen::navigation2d::BakeSettings2D& settings) override;

  private:
    std::shared_ptr<std::atomic<std::uint32_t>> living = std::make_shared<std::atomic<std::uint32_t>>(0);
};

} // namespace consumer_field_plugin
