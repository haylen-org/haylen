#pragma once

#include <cstdint>
#include <optional>

#include "3d/graphics/LodLevels3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::graphics3d {

// Picks the level of detail that each instance, each group and each copy of a view draws, and keeps the levels that a view chose for the next frame.
class DetailLevels3D final {
  public:
    // The surface that asks for the levels of its textures: the sphere around it, the largest scale of its instance and the submesh whose texture coordinates it reads, or none for a cap, whose coordinates count meters.
    struct TexturedSurface {
        math::Sphere3D sphere{};
        float scale = 1.0F;
        const Mesh3D* mesh = nullptr;
        std::uint32_t slot = 0;
    };

    explicit DetailLevels3D(RendererState3D& state) noexcept : shared(state) {}

    void askLevels(const ViewState3D& view, const TexturedSurface& surface, const Material3D& material) const;
    void askCutoutLevels(const Material3D& material) const;
    [[nodiscard]] std::uint32_t pickLevel(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place) const noexcept;

    // How large the view shows a mesh whose sphere covers a share of it, in the pixels that the view renders, or those of the whole image for a view of a part of it.
    [[nodiscard]] LodLevels3D::Sight getSight(const ViewState3D& view, float share) const noexcept;
    [[nodiscard]] static LodLevels3D::Instance getLevelsInstance(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static std::uint32_t pickGroupLevel(const ViewState3D& view, std::uint32_t slot) noexcept;
    [[nodiscard]] static std::optional<int> getMemberStep(const ViewState3D& view, std::uint32_t group, std::uint32_t level) noexcept;
    void beginLevels(ViewState3D& view) const;
    [[nodiscard]] static bool changesLevels(const ViewState3D& view) noexcept;
    static void keepLevels(ViewState3D& view);

  private:
    // The pixels of a tile of the shadow atlas that a texture whose holes let light through covers at most.
    static constexpr float kCutoutPixels = 256.0F;

    RendererState3D& shared;
};

} // namespace haylen::graphics3d
