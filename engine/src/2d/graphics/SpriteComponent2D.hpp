#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/DrawablePool2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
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

namespace haylen::graphics2d {

// The `sprite2d` component type of 2D nodes: a sprite placed at its node, whose world transform turns, scales and moves it, whose world color multiplies its color and whose layer adds to its own. Neighboring sprites of one texture and order draw as one batch.
class SpriteComponent2D final : public nodes::ComponentType {
  public:
    // The values of a sprite. The texture loads by its package path with its filter and wrap, the filter of the app while it names none, the source is `x`, `y`, `width` and `height` in texture pixels, all of the texture when its size is 0, the size is the size of the source when it is 0, and the position, rotation and scale place the sprite inside its node.
    struct Settings {
        std::string texture{};
        std::optional<graphics::Texture::Filter> filter{};
        graphics::Texture::Wrap wrap = graphics::Texture::Wrap::Clamp;
        math::Vec4 source{};
        math::Vec2 position{};
        math::Vec2 size{};
        math::Vec2 scale{1.0F, 1.0F};
        math::Vec2 pivot{0.5F, 0.5F};
        float rotation = 0.0F;
        math::Color color = math::Color::white();
        math::Color flash = math::Color::transparent();
        bool flipHorizontal = false;
        bool flipVertical = false;
        int layer = 0;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One sprite: its settings and the sprite that draws, which keeps what the settings do not describe, such as an effect.
    struct Entry {
        Settings settings{};
        Sprite2D sprite{};
    };

    class Pool final : public DrawablePool2D {
      public:
        explicit Pool(const SpriteComponent2D& spriteType);

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index].settings;
        }

        // Loads the texture that the settings name and gives the sprite the settings, which throws as the assets of the engine do for a texture that does not load.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] std::optional<Bounds> getBounds(std::size_t index, const nodes2d::WorldState2D& world) const override;
        [[nodiscard]] Standing getStanding(std::size_t index, const nodes2d::WorldState2D& world) const override;
        void draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) override;
        void flush(Renderer2D& renderer) override;

        [[nodiscard]] const Sprite2D& getSprite(std::size_t index) const noexcept {
            return entries[index].sprite;
        }

        // Shows the sprite, whose texture and placement the settings take, so saving writes them.
        void setSprite(std::size_t index, const Sprite2D& value);

      private:
        static void describeSprite(const Sprite2D& sprite, Settings& settings);

        // The area around the corners of an area that a transform places.
        [[nodiscard]] static math::Rect2D getArea(const math::Transform2D& placed, const math::Rect2D& area) noexcept;

        assets::Manager& assets;
        const graphics::Device& device;
        std::vector<Entry> entries;

        // The run of neighboring sprites of one texture and order that draws as one batch.
        std::vector<SpriteInstance2D> runSprites;
        graphics::Texture runTexture;
        DrawOrder2D runOrder;
    };

    // Registers the values of a sprite in the types of the engine, and loads textures through the assets of the engine.
    SpriteComponent2D(core::TypeRegistry& types, assets::Manager& manager, const graphics::Device& textureDevice);

    // The sprite of a component of this type, and showing a sprite in it, as the pool does. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static const Sprite2D& getSprite(const nodes::Component& component);
    static void setSprite(const nodes::Component& component, const Sprite2D& value);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "sprite2d";
    }
    [[nodiscard]] std::string_view getGroup() const noexcept override {
        return DrawablePool2D::kGroup;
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
    const graphics::Device& device;
};

} // namespace haylen::graphics2d
