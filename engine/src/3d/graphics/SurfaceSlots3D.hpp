#pragma once

#include <cstddef>

namespace haylen::graphics3d {

// The slots of the program of a surface and of its casters: the uniform blocks, the textures with their samplers and the storage buffers that a draw binds.
class SurfaceSlots3D final {
    SurfaceSlots3D() = delete;

  public:
    // The slots of the uniform blocks. The material blocks of a surface shader take the other slots, and the standard surface takes `kMaterialBlock`.
    static constexpr int kViewBlock = 0;
    static constexpr int kDrawBlock = 2;
    static constexpr int kMaterialBlock = 6;
    static constexpr int kExtensionsBlock = 7;
    static constexpr int kLightsBlock = 3;
    static constexpr int kShadowsBlock = 4;
    static constexpr int kTransmissionBlock = 5;
    static constexpr std::size_t kCopySamplerSlot = 11;

    // The texture array of the maps of a material and its sampler, which repeats, since the standard surface wraps each map by its own wrap.
    static constexpr std::size_t kMapTextureSlot = 9;
    static constexpr std::size_t kMapSamplerSlot = 7;

    // The slot of the map texture in the vertex stage of a displaced surface, which reads it through the sampler of single texels of the deformations.
    static constexpr std::size_t kDisplacementSlot = 10;
    static constexpr std::size_t kCopySlot = 13;

    // The texture array of the decals, which a lit surface that transmits no light reads from the slot of the copy.
    static constexpr std::size_t kDecalLayersSlot = 13;
    static constexpr std::size_t kShadowSlot = 5;
    static constexpr std::size_t kLightDataSlot = 6;
    static constexpr std::size_t kLightSamplerSlot = 6;
    static constexpr std::size_t kLightLayersSlot = 7;

    // The storage slots of the records of the lights, of the words of their clusters, of the table of rectangle lights and of the cells of the fog on the modern tier.
    static constexpr std::size_t kLightRecordsStorage = 0;
    static constexpr std::size_t kClusterWordsStorage = 1;
    static constexpr std::size_t kLtcStorage = 3;
    static constexpr std::size_t kFogStorage = 5;

    static constexpr std::size_t kOcclusionSlot = 8;
    static constexpr std::size_t kReflectionsSlot = 11;
    static constexpr std::size_t kIndirectSlot = 12;

    // The slot of the atlas again, whose depths the percentage-closer soft shadows read one by one, past the depth of the view that soft surfaces read. The sampler of single texels serves the light of the screen, those depths and the transmittance map, and the sampler that blends texels serves the moments.
    static constexpr std::size_t kShadowDepthsSlot = 15;

    // The slot of the reflection cube of the environment of the view, which the lit surfaces read through the sampler that blends texels and levels.
    static constexpr std::size_t kEnvironmentSlot = 16;

    // The slot of the moments of a tile of a variance filter, whose first moment the caustics of its transparent casters read as the depth behind them, which no caster reads beside the environment.
    static constexpr std::size_t kCausticsMomentsSlot = 16;
    static constexpr std::size_t kNearestSamplerSlot = 8;
    static constexpr std::size_t kLinearSamplerSlot = 9;
    static constexpr std::size_t kMatcapSlot = 1;
    static constexpr std::size_t kNormalTextureSlot = 2;

    // The storage slot of the records of the instances on the modern tier.
    static constexpr std::size_t kInstanceRecordsStorage = 2;
    static constexpr std::size_t kViewDepthSlot = 14;
    static constexpr std::size_t kViewDepthSamplerSlot = 11;
    static constexpr std::size_t kViewNormalsSlot = 9;
};

} // namespace haylen::graphics3d
