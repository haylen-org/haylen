#pragma once

#include <cstddef>
#include <optional>

#include "3d/graphics/DecalAtlas3D.hpp"
#include "3d/graphics/FogGrid3D.hpp"
#include "3d/graphics/LightLayers3D.hpp"
#include "3d/graphics/LightsBlock3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowImages3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"

namespace haylen::graphics3d {

// Plans the fog of a view and fills its grid with the light that the air scatters.
class ViewFog3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        ShadowImages3D& shadowImages;
        const DecalAtlas3D& decalAtlas;
        const LightLayers3D& lightLayers;
    };

    explicit ViewFog3D(const Parts& parts) noexcept : shared(parts.shared), shadowImages(parts.shadowImages), decalAtlas(parts.decalAtlas), lightLayers(parts.lightLayers) {}

    void planFog(ViewState3D& view);
    void fillFog(const ViewState3D& view);
    void writeFog(ViewState3D& view, std::size_t globals) const;
    static void writeAir(ViewState3D& view);

    // Whether the air of an atmosphere lies in front of the surfaces of the view.
    [[nodiscard]] static bool seesAir(const ViewState3D& view);

  private:
    [[nodiscard]] static float getFogVolumesReach(const ViewState3D& view);
    [[nodiscard]] static FogGrid3D::Eye makeFogEye(const ViewState3D& view) noexcept;
    static void writeFogOptions(ViewState3D& view);
    static void writeFogVolumes(ViewState3D& view);
    [[nodiscard]] static LightsBlock3D::FogVolumeRecord makeFogVolumeRecord(const lighting3d::FogVolume3D& volume, bool surrounded, double time) noexcept;

    RendererState3D& shared;
    ShadowImages3D& shadowImages;
    const DecalAtlas3D& decalAtlas;
    const LightLayers3D& lightLayers;
    std::optional<FogGrid3D::Programs> fogPrograms;
};

} // namespace haylen::graphics3d
