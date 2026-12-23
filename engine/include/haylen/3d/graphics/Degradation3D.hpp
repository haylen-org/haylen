#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// Something that the 3D views of a frame drew with less than the app asked for, because of the device or of a limit of the renderer: its kind, the name of the effect or the antialiasing for the kinds that have one, the sentence that says why, and how many of what the kind counts the frame drew that way, once for each view.
struct Degradation3D {
    enum class Kind : std::uint8_t {
        Effect,
        PostEffect,
        Antialiasing,
        ColorFormat,
        Environment,
        Samples,
        SampleResolve,
        Transparency,
        Transmission,
        TransmissionBlur,
        Stencil,
        Splats,
        Outlines,
        AutoExposure,
        Shadows,
        ShadowsCut,
        ShadowAtlas,
        ShadowTiles,
        ShadowEdges,
        ShadowFilter,
        ShadowTransmittance,
        ScreenShadows,
        ScreenShadowsCut,
        Caustics,
        Anchors,
        SceneDepth,
        DebugDepth,
        DebugDrawings,
        StreamedLevels,
        ReflectionProbes,
        ReflectionProbeTiles,
        VariableRateShading,
        LightProbeGrids,
        LightProbeGridTiles,
        LightProbeGridRays,
        VolumetricFog,
        FogVolumes,
        FogVolumesCut,
        PathTracing,
        VolumetricClouds,
    };

    Kind kind = Kind::Effect;
    std::string name;
    std::string reason;
    std::size_t count = 0;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Degradation3D::Kind> : EnumTable<haylen::graphics3d::Degradation3D::Kind> {
    static constexpr std::array<Entry, 40> kNames{{{"effect", Value::Effect}, {"postEffect", Value::PostEffect}, {"antialiasing", Value::Antialiasing}, {"colorFormat", Value::ColorFormat}, {"environment", Value::Environment}, {"samples", Value::Samples}, {"sampleResolve", Value::SampleResolve}, {"transparency", Value::Transparency}, {"transmission", Value::Transmission}, {"transmissionBlur", Value::TransmissionBlur}, {"stencil", Value::Stencil}, {"splats", Value::Splats}, {"outlines", Value::Outlines}, {"autoExposure", Value::AutoExposure}, {"shadows", Value::Shadows}, {"shadowsCut", Value::ShadowsCut}, {"shadowAtlas", Value::ShadowAtlas}, {"shadowTiles", Value::ShadowTiles}, {"shadowEdges", Value::ShadowEdges}, {"shadowFilter", Value::ShadowFilter}, {"shadowTransmittance", Value::ShadowTransmittance}, {"screenShadows", Value::ScreenShadows}, {"screenShadowsCut", Value::ScreenShadowsCut}, {"caustics", Value::Caustics}, {"anchors", Value::Anchors}, {"sceneDepth", Value::SceneDepth}, {"debugDepth", Value::DebugDepth}, {"debugDrawings", Value::DebugDrawings}, {"streamedLevels", Value::StreamedLevels}, {"reflectionProbes", Value::ReflectionProbes}, {"reflectionProbeTiles", Value::ReflectionProbeTiles}, {"variableRateShading", Value::VariableRateShading}, {"lightProbeGrids", Value::LightProbeGrids}, {"lightProbeGridTiles", Value::LightProbeGridTiles}, {"lightProbeGridRays", Value::LightProbeGridRays}, {"volumetricFog", Value::VolumetricFog}, {"fogVolumes", Value::FogVolumes}, {"fogVolumesCut", Value::FogVolumesCut}, {"pathTracing", Value::PathTracing}, {"volumetricClouds", Value::VolumetricClouds}}};
};

} // namespace haylen::core
