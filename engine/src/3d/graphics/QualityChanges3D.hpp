#pragma once

#include <optional>
#include <string_view>

#include "3d/graphics/QualityController3D.hpp"
#include "3d/graphics/ReflectionProbes3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowCache3D.hpp"
#include "3d/graphics/ShadowMaps3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/ViewCulling3D.hpp"
#include "3d/graphics/ViewPreparations3D.hpp"
#include "haylen/3d/graphics/QualityAdaptation3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/platform/ThermalState.hpp"

namespace haylen::graphics3d {

// Holds a change of the quality back until its programs compiled, and lowers the quality of a frame that takes too long.
class QualityChanges3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        const ShadowPlanner3D& planner;
        const ShadowCache3D& shadowCache;
        ReflectionProbes3D& reflectionProbes;
        const ViewCulling3D& viewCulling;
        ShadowMaps3D& shadowMaps;
        ViewPreparations3D& viewPreparations;
    };

    explicit QualityChanges3D(const Parts& parts) noexcept : shared(parts.shared), planner(parts.planner), shadowCache(parts.shadowCache), reflectionProbes(parts.reflectionProbes), viewCulling(parts.viewCulling), shadowMaps(parts.shadowMaps), viewPreparations(parts.viewPreparations) {}

    void prepareQuality();
    void finishQualityChange();
    void setHeat(platform::ThermalState thermal, bool powerSaving) noexcept;
    [[nodiscard]] std::optional<QualityAdaptation3D> getQualityAdaptation() const;
    void setGpuTime(const std::optional<gpu::Device::GpuFrameTime>& time, double interval, double work);
    void startAdaptation(QualityController3D::Start from = QualityController3D::Start::Whole);

    // The size that the views of the app start with, which suits the screen of a mobile device whose GPU nothing measures, unless the app names a size.
    [[nodiscard]] QualityController3D::Start getStart(bool named) const noexcept;
    void noteUses() noexcept;

  private:
    void takeAdaptation();
    [[nodiscard]] std::string_view describeReason() const noexcept;

    RendererState3D& shared;
    const ShadowPlanner3D& planner;
    const ShadowCache3D& shadowCache;
    ReflectionProbes3D& reflectionProbes;
    const ViewCulling3D& viewCulling;
    ShadowMaps3D& shadowMaps;
    ViewPreparations3D& viewPreparations;
    QualityController3D qualityController;
    QualityController3D::Uses qualityUses;

    // Whether the last frame drew a view of 3D, whose time alone tells of the quality.
    bool drewViews = false;
};

} // namespace haylen::graphics3d
