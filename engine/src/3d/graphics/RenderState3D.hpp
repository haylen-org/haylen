#pragma once

#include <optional>

#include "haylen/3d/graphics/Material3D.hpp"

namespace haylen::graphics3d {

// The render state that a material sets on its pipelines: how its blended light lays over what lies behind it, its test and bias of depth, the channels it writes and its stencil, with whether the view that it draws in holds a stencil beside its depth, whose format every pipeline of the view takes, and whether the surface shades at the rates of the tiles of its view. The equation is the one of the mode `Custom` alone, so materials that blend the same way share their pipelines, and the reference of the stencil stays out, since each draw applies its own.
struct RenderState3D {
    Material3D::Blend blend = Material3D::Blend::Normal;
    Material3D::BlendEquation equation{};
    Material3D::DepthTest depthTest = Material3D::DepthTest::Nearer;
    float depthBias = 0.0F;
    float depthBiasSlope = 0.0F;
    Material3D::ColorWrite colorWrite{};
    std::optional<Material3D::Stencil> stencil{};
    bool stencilDepth = false;
    bool coarse = false;

    // Whether the draw changes the stencil alone, through both faces, and writes no color and no depth.
    bool marks = false;

    [[nodiscard]] static RenderState3D of(const Material3D::Options& options) noexcept {
        std::optional<Material3D::Stencil> stencil = options.stencil;
        if (stencil) {
            stencil->reference = 0;
        }

        return {
            .blend = options.blend,
            .equation = options.blend == Material3D::Blend::Custom ? options.blendEquation : Material3D::BlendEquation{},
            .depthTest = options.depthTest,
            .depthBias = options.depthBias,
            .depthBiasSlope = options.depthBiasSlope,
            .colorWrite = options.colorWrite,
            .stencil = stencil,
        };
    }

    [[nodiscard]] bool isDefault() const noexcept {
        return *this == RenderState3D{};
    }

    friend bool operator==(const RenderState3D&, const RenderState3D&) = default;
};

} // namespace haylen::graphics3d
