#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/BillboardPool3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Sprite3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

class BillboardKit3D;

// The `sprite3d` component type of 3D nodes: a `Sprite3D` in the render world of the world of its tree at the world transform of its node. A component without a texture shows nothing.
class SpriteComponent3D final : public nodes::ComponentType {
  public:
    // The values of a sprite, with the words and the meanings of `Sprite3D::Options` and `Billboard3D`. The texture loads by its package path with its filter and wrap, the filter of the app while it names none, and the source is `x`, `y`, `width` and `height` in texture pixels, all of the texture when its size is 0.
    struct Settings {
        std::string texture{};
        std::optional<graphics::Texture::Filter> filter{};
        graphics::Texture::Wrap wrap = graphics::Texture::Wrap::Clamp;
        math::Vec4 source{};
        math::Vec2 offset{};
        math::Vec2 originalSize{};
        math::Vec2 size{};
        math::Vec2 pivot{0.5F, 0.5F};
        float rotation = 0.0F;
        bool flipHorizontal = false;
        bool flipVertical = false;
        math::Color color = math::Color::white();
        Material3D::AlphaMode alphaMode = Material3D::AlphaMode::Blend;
        float alphaCutoff = 0.5F;
        Billboard3D billboard{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    class Pool final : public BillboardPool3D<Settings, graphics::Texture, Sprite3D> {
      public:
        Pool(const SpriteComponent3D& spriteType, nodes3d::NodeTree3D& owner);

      protected:
        void refresh(Entry& entry) override;

      private:
        std::shared_ptr<BillboardKit3D> kit;
        assets::Manager& assets;
        const graphics::Device& device;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes and loads textures through the assets of the engine.
    SpriteComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<BillboardKit3D> sharedKit, assets::Manager& manager, const graphics::Device& textureDevice);

    // Shows a texture in a component of this type, which saving names by the package path it loaded from. Throws as `nodes::ComponentStore::locate` does.
    static void setTexture(const nodes::Component& component, const graphics::Texture& texture);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "sprite3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::vector<Asset> getAssets(const core::Json& options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    std::shared_ptr<const MeshComponent3D> meshes;
    std::shared_ptr<BillboardKit3D> kit;
    assets::Manager& assets;
    const graphics::Device& device;
};

} // namespace haylen::graphics3d
