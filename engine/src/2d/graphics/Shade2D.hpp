#pragma once

#include <array>
#include <cstdint>

#include "haylen/2d/graphics/SpriteData2D.hpp"

namespace haylen::graphics {
class TextureResource;
}

namespace haylen::graphics2d {

struct MaterialResource2D;

// How the draws of a command are shaded: the material with a copy of the values it had when they were made, and in lit canvases how they take light.
struct Shade2D {
    MaterialResource2D* material = nullptr;
    std::uint32_t revision = 0;
    std::uint32_t version = 0;

    // Where the copy of the material starts in the uniform bytes and the textures of the frame.
    std::uint32_t uniformBegin = 0;
    std::uint32_t textureBegin = 0;

    // The part mask of recolored draws.
    graphics::TextureResource* partMask = nullptr;

    // The textures of a batch after its first, which the sprites of the batch program pick by their data, where the slots past the last texture repeat the first.
    std::array<graphics::TextureResource*, SpriteData2D::kMaxTextures - 1> batchTextures{};

    graphics::TextureResource* normalMap = nullptr;
    float specular = 0.0F;
    float shininess = 0.0F;
    float emission = 0.0F;
    std::uint8_t lightMask = 1;
    std::int16_t layer = 0;
    bool unshaded = false;

    // Tells whether draws of both shades can share a command, which takes the same material values, the same textures and the same lighting.
    [[nodiscard]] bool matches(const Shade2D& other) const noexcept {
        return material == other.material && revision == other.revision && version == other.version && partMask == other.partMask && batchTextures == other.batchTextures && normalMap == other.normalMap && specular == other.specular && shininess == other.shininess && emission == other.emission && lightMask == other.lightMask && layer == other.layer && unshaded == other.unshaded;
    }
};

} // namespace haylen::graphics2d
