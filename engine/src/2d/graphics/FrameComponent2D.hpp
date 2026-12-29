#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DrawablePool2D.hpp"
#include "haylen/2d/graphics/NineSlice2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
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

namespace haylen::graphics2d {

// The `frame2d` component type of 2D nodes: a nine-slice frame of a size around its pivot, whose pieces turn and scale with its node like sprites.
class FrameComponent2D final : public nodes::ComponentType {
  public:
    // The values of a frame. The texture loads by its package path with its filter and wrap, the filter of the app while it names none, the source is `x`, `y`, `width` and `height` in texture pixels, all of the texture when its size is 0, and the borders that cut it are `left`, `top`, `right` and `bottom`. Nine pieces, each `x`, `y`, `width` and `height` row by row from the top-left corner, take the place of the source and the borders, such as the pieces that an atlas packs apart.
    struct Settings {
        std::string texture{};
        std::optional<graphics::Texture::Filter> filter{};
        graphics::Texture::Wrap wrap = graphics::Texture::Wrap::Clamp;
        math::Vec4 source{};
        math::Vec4 borders{};
        std::vector<math::Vec4> pieces{};
        NineSlice2D::Fill fill = NineSlice2D::Fill::Stretch;
        math::Vec2 size{};
        math::Vec2 pivot{0.5F, 0.5F};
        math::Color color = math::Color::white();
        float borderScale = 1.0F;
        int layer = 0;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One frame: its settings and the slice that the texture, the source and the borders cut.
    struct Entry {
        Settings settings{};
        NineSlice2D slice{};
    };

    class Pool final : public DrawablePool2D {
      public:
        explicit Pool(const FrameComponent2D& frameType);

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

        // Loads the texture and cuts the slice, and throws `std::invalid_argument` for a negative size, a border scale that is not positive, borders that do not fit inside the source and pieces that are not nine.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] std::optional<Bounds> getBounds(std::size_t index, const nodes2d::WorldState2D& world) const override;
        [[nodiscard]] Standing getStanding(std::size_t index, const nodes2d::WorldState2D& world) const override;
        void draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) override;

        // Cuts the frame from a texture, which saving names by its path.
        void setTexture(std::size_t index, const graphics::Texture& value);

      private:
        static void cut(Entry& entry);
        [[nodiscard]] static NineSlice2D cutBorders(const graphics::Texture& texture, const Settings& settings);
        [[nodiscard]] static NineSlice2D cutPieces(const graphics::Texture& texture, const Settings& settings);

        assets::Manager& assets;
        const graphics::Device& device;
        std::vector<Entry> entries;

        // Reused by the draws, so drawing allocates nothing once they have grown.
        std::vector<NineSlice2D::Patch> patches;
        std::vector<SpriteInstance2D> pieces;
    };

    // Registers the values of a frame in the types of the engine, and loads textures through the assets of the engine.
    FrameComponent2D(core::TypeRegistry& types, assets::Manager& manager, const graphics::Device& textureDevice);

    // Cuts a component of this type from a texture, as the pool does. Throws as `nodes::ComponentStore::locate` does.
    static void setTexture(const nodes::Component& component, const graphics::Texture& value);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "frame2d";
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
    static constexpr std::size_t kPieces = 9;
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::TwoD};

    assets::Manager& assets;
    const graphics::Device& device;
};

} // namespace haylen::graphics2d
