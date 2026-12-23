#pragma once

#include <array>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "3d/graphics/BillboardPool3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/Text3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/text/Alignment.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/LineHeight.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::text {
class FontLibrary;
}

namespace haylen::graphics3d {

class BillboardKit3D;

// The `text3d` component type of 3D nodes: a `Text3D` in the render world of the world of its tree at the world transform of its node.
class TextComponent3D final : public nodes::ComponentType {
  public:
    // The values of a text, with the words and the meanings of `text::Style`, `Text3D::Options` and `Billboard3D`. The font loads by its package path, and an empty path takes the default font of the engine.
    struct Settings {
        std::string font{};
        std::string text{};
        float size = 32.0F;
        math::Color color = math::Color::white();
        float outlineWidth = 0.0F;
        math::Color outlineColor = math::Color::black();
        math::Vec2 shadowOffset{};
        math::Color shadowColor = math::Color::transparent();
        float shadowBlur = 0.0F;
        text::Alignment align = text::Alignment::Start;
        float maxWidth = 0.0F;
        float maxHeight = 0.0F;
        float minScale = 1.0F;
        bool wrap = true;
        float lineSpacing = 1.2F;
        text::LineHeight lineHeight = text::LineHeight::Natural;
        math::Vec2 anchor{0.5F, 0.5F};
        Billboard3D billboard{};
        bool followsTextScale = true;
        bool followsContrast = true;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // The family that draws a component, null for the default one, and the path of its font, empty for the default family and one made in code.
    struct Source {
        std::shared_ptr<text::FontFamily> family{};
        std::string path{};
    };

    class Pool final : public BillboardPool3D<Settings, Source, Text3D> {
      public:
        Pool(const TextComponent3D& textType, nodes3d::NodeTree3D& owner);

      protected:
        void refresh(Entry& entry) override;

      private:
        std::shared_ptr<BillboardKit3D> kit;
        assets::Manager& assets;
        text::FontLibrary& fonts;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes, loads fonts through the assets of the engine and takes the default family of the library.
    TextComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<BillboardKit3D> sharedKit, assets::Manager& manager, text::FontLibrary& library);

    // Draws a component of this type in a family made in code, which saving leaves out. Throws as `nodes::ComponentStore::locate` does, and `std::invalid_argument` for no family.
    static void setFamily(const nodes::Component& component, std::shared_ptr<text::FontFamily> family);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "text3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    std::shared_ptr<const MeshComponent3D> meshes;
    std::shared_ptr<BillboardKit3D> kit;
    assets::Manager& assets;
    text::FontLibrary& fonts;
};

} // namespace haylen::graphics3d
