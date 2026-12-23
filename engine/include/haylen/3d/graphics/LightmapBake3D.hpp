#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/LightInstance3D.hpp"

namespace haylen::graphics3d {

// How `Renderer3D::bakeLightmap` gathers the light of a mesh of a world into a lightmap while the app runs, on the GPU and over many frames.
struct LightmapBake3D {
    // The light that each texel holds, four linear numbers for each, the illuminance of red, green and blue and a 1, the top row first, as `MeshTools3D::encodeLightmap` takes it.
    struct Result {
        int width = 0;
        int height = 0;
        std::vector<float> texels{};
    };

    static constexpr int kMaxSide = 4096;
    static constexpr int kMaxSamples = 65536;
    static constexpr int kMaxBounces = 32;

    // The samples come in this many parts, whose differences tell the noise from the light, so their count is rounded up to a multiple of it.
    static constexpr int kSampleParts = 16;

    // The size of the lightmap in texels.
    int width = 0;
    int height = 0;

    // The paths of light that each texel follows, and the most surfaces that the light of each bounces off.
    int samples = 256;
    int bounces = 8;

    // The seconds that a frame may take while the bake runs, so the app goes on answering.
    float frameTime = 1.0F / 30.0F;

    // The instances that throw their light and their shadows on the mesh, by a layer that they share with these. What moves belongs in another layer.
    std::uint32_t layers = std::numeric_limits<std::uint32_t>::max();

    // The copy of an instance of a batch that the lightmap belongs to.
    std::optional<std::size_t> copy{};

    // The lights whose direct light the lightmap holds beside what bounces, which must light its mesh no more afterwards, and the lights that it leaves out. It holds only the bounces of every other lamp, area and sun, and always the whole light of the sky and of the surfaces that glow. It holds the whole of an ambient or a hemisphere light unless `realTime` names it, and a name in `baked` changes nothing.
    std::vector<LightInstance3D> baked{};
    std::vector<LightInstance3D> realTime{};

    // Throws `std::invalid_argument` with a sentence for a value out of its range or a light in both lists.
    void check() const;
};

} // namespace haylen::graphics3d
