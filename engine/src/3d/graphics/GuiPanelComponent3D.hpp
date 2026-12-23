#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <variant>

#include "3d/graphics/BillboardPool3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

class GuiPanels3D;

// The `guiPanel3d` component type of 3D nodes: a `GuiPanel3D` in the render world of the world of its tree at the world transform of its node, whose GUIs mount on the surface of its panel.
class GuiPanelComponent3D final : public nodes::ComponentType {
  public:
    // The values of a panel, with the words and the meanings of `GuiPanel3D::Options`, whose transform is that of the node.
    struct Settings {
        GuiPanel3D::Options panel{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    class Pool final : public BillboardPool3D<Settings, std::monostate, GuiPanel3D> {
      public:
        Pool(const GuiPanelComponent3D& panelType, nodes3d::NodeTree3D& owner);

        [[nodiscard]] const std::shared_ptr<GuiPanel3D>& getPanel(std::size_t index);

      protected:
        void refresh(Entry& entry) override;

      private:
        std::shared_ptr<GuiPanels3D> panels;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes.
    GuiPanelComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<GuiPanels3D> sharedPanels);

    // The panel of a component of this type. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static std::shared_ptr<GuiPanel3D> getPanel(const nodes::Component& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "guiPanel3d";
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
    std::shared_ptr<GuiPanels3D> panels;
};

} // namespace haylen::graphics3d
