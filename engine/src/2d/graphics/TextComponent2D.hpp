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
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/text/Alignment.hpp"
#include "haylen/text/LineHeight.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::text {
class Font;
}

namespace haylen::graphics2d {

// The `text2d` component type of 2D nodes: a block of text in a font, placed at its node like a sprite, whose world color multiplies the colors of the text, its outline and its shadow.
class TextComponent2D final : public nodes::ComponentType {
  public:
    // The values of a block of text, with the meanings of `text::Style`. The font loads by its package path, and an empty path takes the default font of the engine.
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
        math::Vec2 anchor{};
        int layer = 0;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One block of text: its settings, the font that draws it, the path that font loaded from, empty for the default font and for a font made in code, whether it follows the default font of the font library, the revision of the font that measured it, its style and the area that the block covers around its node.
    struct Entry {
        Settings settings{};
        std::shared_ptr<text::Font> font{};
        std::string fontPath{};
        bool followsDefault = false;
        std::uint64_t fontRevision = 0;
        text::Style style{};
        math::Rect2D bounds{};
    };

    class Pool final : public DrawablePool2D {
      public:
        Pool(const TextComponent2D& textType, core::Engine& owner);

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

        // Loads the font that the settings name, which throws as the assets of the engine do for a font that does not load, and measures the text.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] std::optional<Bounds> getBounds(std::size_t index, const nodes2d::WorldState2D& world) const override;
        [[nodiscard]] Standing getStanding(std::size_t index, const nodes2d::WorldState2D& world) const override;
        void draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) override;

        // Draws the text in a font made in code, which saving leaves out.
        void setFont(std::size_t index, std::shared_ptr<text::Font> value);

      private:
        void measure(Entry& entry);

        // Takes the default font that another family replaced, and measures again a text whose font changed.
        void refresh(Entry& entry);

        core::Engine& engine;
        std::vector<Entry> entries;
    };

    // Registers the values of a block of text in the types of the engine, and loads fonts through the engine.
    TextComponent2D(core::TypeRegistry& types, core::Engine& owner);

    // Draws a component of this type in a font made in code, as the pool does. Throws as `nodes::ComponentStore::locate` does, and `std::invalid_argument` for no font.
    static void setFont(const nodes::Component& component, std::shared_ptr<text::Font> value);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "text2d";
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
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::TwoD};

    core::Engine& engine;
};

} // namespace haylen::graphics2d
