#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "3d/graphics/TextMesher3D.hpp"
#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TextCurve.hpp"

namespace haylen::graphics {
class Device;
class TextureResource;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Shaders3D;

// What the sprites and texts of 3D of an engine draw with, shared between those that look alike, so a crowd of one sheet or a page of names draws as few materials and meshes as it can: the quads of sprites, the materials of both and the pictures of color glyphs. A material and a picture live as long as a sprite or a text holds them.
class BillboardKit3D final {
  public:
    // How the frame of a sprite draws besides its billboard.
    struct SpriteLook {
        Billboard3D billboard{};
        Material3D::AlphaMode alphaMode = Material3D::AlphaMode::Blend;
        float alphaCutoff = 0.5F;

        friend bool operator==(const SpriteLook&, const SpriteLook&) = default;
    };

    BillboardKit3D(graphics::Device& graphicsDevice, const Shaders3D& shaderPackages) noexcept;

    // Lets go of the device and the shaders, before they end. A sprite or a text that a script still holds draws no more.
    void stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept {
        return device != nullptr;
    }

    // How the person asked the system for text to read, which the texts that follow it draw by: how large it draws text of each size and whether it asked for more contrast. The revision counts the changes, so a text tells when it builds its letters again.
    void setReading(const platform::TextCurve& curve, bool contrast) noexcept;
    [[nodiscard]] const platform::TextCurve& getTextCurve() const noexcept {
        return textCurve;
    }
    [[nodiscard]] bool isHighContrast() const noexcept {
        return highContrast;
    }
    [[nodiscard]] std::uint64_t getReadingRevision() const noexcept {
        return readingRevision;
    }

    // A quad over the rectangle of the plane of `x` and `y`, whose texture coordinates run from 0 at its top left to 1.
    [[nodiscard]] Mesh3D getQuad(const math::Rect2D& rect, const Billboard3D& billboard);
    [[nodiscard]] std::shared_ptr<const Material3D> getSpriteMaterial(const SpriteLook& look, const graphics::Texture& texture);
    [[nodiscard]] std::shared_ptr<const Material3D> getTextMaterial(const Billboard3D& billboard, const TextMesher3D::Look& look);

    // The picture of a color glyph, with mipmaps, so it stays clean at any distance.
    [[nodiscard]] graphics::Texture getPicture(const graphics::VectorImage& image);
    [[nodiscard]] Mesh3D createMesh(const MeshData3D& data);
    void updateMesh(Mesh3D& mesh, const MeshData3D& data);

  private:
    // The longest side of the picture of a color glyph, in pixels.
    static constexpr float kPictureSide = 256.0F;

    // The quads that stay for the next sprites, the last ones first.
    static constexpr std::size_t kKeptQuads = 64;

    struct Quad {
        math::Rect2D rect{};
        bool turning = false;
        Mesh3D mesh{};
    };

    // A material by what it draws, with its texture named by its number, so the entry holds no texture alive.
    struct SpriteEntry {
        SpriteLook look{};
        std::uint32_t texture = 0;
        std::weak_ptr<const Material3D> material{};
    };

    struct TextEntry {
        Billboard3D billboard{};
        TextMesher3D::Look look{};
        std::uint32_t texture = 0;
        std::weak_ptr<const Material3D> material{};
    };

    struct Picture {
        std::uint32_t image = 0;
        std::weak_ptr<graphics::TextureResource> texture{};
    };

    // Only the settings that reach a material tell two apart, so sprites that differ in their size or their layers share one.
    [[nodiscard]] static Billboard3D keepSurface(const Billboard3D& billboard) noexcept;

    graphics::Device* device = nullptr;
    const Shaders3D* shaders = nullptr;
    std::vector<Quad> quads;
    std::vector<SpriteEntry> sprites;
    std::vector<TextEntry> texts;
    std::vector<Picture> pictures;
    platform::TextCurve textCurve;
    bool highContrast = false;
    std::uint64_t readingRevision = 0;
};

} // namespace haylen::graphics3d
