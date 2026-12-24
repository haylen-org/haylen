#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "3d/graphics/CloudVolumes3D.hpp"
#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SkyLights3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Marches through the clouds with a body of the atmosphere of a view and lays them over its light.
class CloudDrawer3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        EnvironmentBaker3D& environments;
        CloudVolumes3D& cloudVolumes;
        const DrawBinder3D& binder;
        const SkyLights3D& skyLights;
    };

    explicit CloudDrawer3D(const Parts& parts) noexcept : shared(parts.shared), environments(parts.environments), cloudVolumes(parts.cloudVolumes), binder(parts.binder), skyLights(parts.skyLights) {}

    void marchClouds(ViewState3D& view);
    void layClouds(const ViewState3D& view, bool adds);
    [[nodiscard]] static bool blends(const ViewState3D& view, const std::vector<Material3D>& materials) noexcept;
    [[nodiscard]] static bool isBehindClouds(ViewState3D& view, math::Vec3 point, std::uint64_t arrival);
    [[nodiscard]] static std::size_t findCloudsCopied(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::size_t end);

  private:
    // The optical depth of the clouds between the eye and an instance from which it draws behind them, and the one under which it draws before them again.
    static constexpr float kEntersClouds = 1.0F;
    static constexpr float kLeavesClouds = 0.5F;

    // The clouds with a body: how finely a view marches through them, its image of them and their place in its pass.
    [[nodiscard]] CloudVolumes3D::Detail getCloudDetail(const ViewState3D& view) const noexcept;
    [[nodiscard]] CloudVolumes3D::Frame makeCloudFrame(const ViewState3D& view, std::array<CloudVolumes3D::Eye, gpu::Device::kMultiviewViews>& eyes) const;

    RendererState3D& shared;
    EnvironmentBaker3D& environments;
    CloudVolumes3D& cloudVolumes;
    const DrawBinder3D& binder;
    const SkyLights3D& skyLights;
};

} // namespace haylen::graphics3d
