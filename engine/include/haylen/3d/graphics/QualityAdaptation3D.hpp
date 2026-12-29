#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// What the 3D renderer takes away from the quality of the app at the moment, so the frames keep their budget, as `Quality3D::Adaptive` describes.
struct QualityAdaptation3D {
    // The last step that the renderer took: none while the views draw the whole quality, the size of the views, the steps through the clouds with a body, the faces of the reflection probes, the tiles of the spot and point lights or the cascades of the directional light.
    enum class Step : std::uint8_t {
        None,
        Resolution,
        Clouds,
        ReflectionProbes,
        LocalShadows,
        SunShadows,
    };

    // Why the renderer took it: the GPU passed the budget of the app, the frames of a device that does not measure its GPU came late or have not yet shown that larger views fit, or the GPU passed the smaller one of a hot device or of a device that saves power.
    enum class Reason : std::uint8_t {
        None,
        GpuTime,
        Thermal,
        PowerSaving,
        Pace,
    };

    Step step = Step::None;
    Reason reason = Reason::None;

    // What multiplies the resolution scale of the cameras, and the texels on a side of the shadows of the spot and point lights and of the directional light that leave them to the quality.
    float resolutionScale = 1.0F;
    float localShadowScale = 1.0F;
    float sunShadowScale = 1.0F;

    // What multiplies the steps that a view marches through the clouds with.
    float cloudStepScale = 1.0F;

    // The faces that a frame draws for the reflection probes that leave them to the quality.
    int facesPerFrame = 1;

    // Whether the device measures the time of the GPU. Without it the pace of the frames takes the steps.
    bool measured = false;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::QualityAdaptation3D::Step> : EnumTable<haylen::graphics3d::QualityAdaptation3D::Step> {
    static constexpr std::array<Entry, 6> kNames{{{"none", Value::None}, {"resolution", Value::Resolution}, {"clouds", Value::Clouds}, {"reflectionProbes", Value::ReflectionProbes}, {"localShadows", Value::LocalShadows}, {"sunShadows", Value::SunShadows}}};
};

template <> struct EnumNames<haylen::graphics3d::QualityAdaptation3D::Reason> : EnumTable<haylen::graphics3d::QualityAdaptation3D::Reason> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"gpuTime", Value::GpuTime}, {"thermal", Value::Thermal}, {"powerSaving", Value::PowerSaving}, {"pace", Value::Pace}}};
};

} // namespace haylen::core
