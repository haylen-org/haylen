#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/LitPool2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::graphics2d {

// The `light2d` component type of 2D nodes: a light of the lit canvases that the tree of its node draws into, at the world place of the node, turned with it, scaled by the size of its scale and tinted by its world color.
class LightComponent2D final : public nodes::ComponentType {
  public:
    // The options of the light, whose place, turn and scale come from the node, and the package path of its texture with its filter and wrap. A light without a path keeps the texture that code gave it.
    struct Settings {
        lighting2d::Light2D light{};
        std::string texture{};
        graphics::Texture::Filter filter = graphics::Texture::Filter::Linear;
        graphics::Texture::Wrap wrap = graphics::Texture::Wrap::Clamp;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    class Pool final : public LitPool2D {
      public:
        Pool(const LightComponent2D& lightType, assets::Manager& manager);

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index];
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index];
        }

        // Loads the texture, and throws as `lighting2d::Light2D::validate` does for options out of their range.
        void apply(std::size_t index) override;

        // Keeps the inner angle of the cone within the outer one, and what must not be negative at zero or more.
        void limit(std::size_t index, std::span<const core::TypeDescriptor::Property* const> written) override;
        void copy(std::size_t index, const nodes::Node& node) override;
        void run(nodes::Phase phase, const Batch& batch) override;
        bool draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world, const math::Rect2D& view) override;

        // The light at the world state of its node, or nothing for one that does not shine, such as the light of a node that is scaled to nothing.
        [[nodiscard]] std::optional<lighting2d::Light2D> place(std::size_t index, const nodes2d::WorldState2D& world) const;

        // Shines through a texture, which saving names by its path.
        void setTexture(std::size_t index, const graphics::Texture& value);

      private:
        assets::Manager& assets;
        std::vector<Settings> entries;
    };

    // Registers the values of a light in the types of the engine, and loads textures through the assets of the engine.
    LightComponent2D(core::TypeRegistry& types, assets::Manager& manager);

    // Shines a component of this type through a texture, as the pool does. Throws as `nodes::ComponentStore::locate` does.
    static void setTexture(const nodes::Component& component, const graphics::Texture& value);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "light2d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::vector<Asset> getAssets(const core::Json& options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::TwoD};

    assets::Manager& assets;
};

} // namespace haylen::graphics2d
