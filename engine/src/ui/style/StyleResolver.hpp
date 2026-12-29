#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/motion/MotionStyle.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/PartStyle.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "haylen/ui/style/StyleKey.hpp"
#include "haylen/ui/style/StyleLayer.hpp"

namespace haylen::ui {

// Resolves the style of a node from its layers, each over the ones before it: the defaults of its kind, the style that a kind added while the app runs gives itself and that of its variant, the component style of its kind in its theme and then that of its variant, its classes in their order, and its own style. Inside each layer the blocks of the states and conditions that hold apply over its base values.
class StyleResolver final {
  public:
    // The layers of the style of one node, which name the styles of its theme and never copy them.
    class Layers final {
      public:
        Layers(const ComponentStyle& kindDefaults, const KindDescriptor& kindDescriptor, const Theme& nodeTheme, std::string_view variantName, std::span<const std::string> classNames, const ComponentStyle* own) noexcept : defaults(kindDefaults), kind(kindDescriptor), theme(nodeTheme), variant(variantName), classes(classNames), node(own) {}

        // Calls the visitor with each layer in the order they apply.
        template <typename Visitor> void visit(Visitor&& visitor) const {
            visitNamed([&](const ComponentStyle& style, StyleLayer, std::string_view) { visitor(style); });
        }

        // Calls the visitor with each layer in the order they apply, what layer it is and its name, the variant or the class, which is empty for the others.
        template <typename Visitor> void visitNamed(Visitor&& visitor) const {
            visitor(defaults, StyleLayer::Kind, std::string_view());
            const Theme::KindStyles& own = kind.getStyles();
            if (own.style) {
                visitor(*own.style, StyleLayer::Kind, std::string_view());
            }

            if (const auto found = variant.empty() ? own.variants.end() : own.variants.find(variant); found != own.variants.end()) {
                visitor(*found->second, StyleLayer::Kind, variant);
            }

            if (const ComponentStyle* style = findOfKind({})) {
                visitor(*style, StyleLayer::Theme, std::string_view());
            }

            if (const ComponentStyle* style = variant.empty() ? nullptr : findOfKind(variant)) {
                visitor(*style, StyleLayer::Variant, variant);
            }

            for (const std::string& name : classes) {
                if (const ComponentStyle* style = theme.findClass(name)) {
                    visitor(*style, StyleLayer::Class, std::string_view(name));
                }
            }

            if (node != nullptr) {
                visitor(*node, StyleLayer::Node, std::string_view());
            }
        }

        // Calls the visitor with the theme roles of each layer that sets some, in the order they apply.
        template <typename Visitor> void visitRoles(Visitor&& visitor) const {
            // clang-format off
            visit([&](const ComponentStyle& style) {
                if (style.getRoles() != nullptr) {
                    visitor(style.getRoles());
                }
            });
            // clang-format on
        }

        // The kind of the node, which names the parts and the style properties that the layers set.
        [[nodiscard]] const KindDescriptor& getKind() const noexcept {
            return kind;
        }

        // Every state and condition that a block of a layer names.
        [[nodiscard]] StyleKey getKeys() const noexcept;

        // Whether a layer gives the node or a part values for an edge of its life.
        [[nodiscard]] bool hasEdge(PartStyle::Edge edge) const noexcept;

        // What changes between the values for two keys in any layer.
        [[nodiscard]] std::uint8_t getReach(StyleKey from, StyleKey to) const noexcept;

      private:
        // The style that the theme gives the kind, or one of its variants, under its full name or else under the name that trees write for it, or null.
        [[nodiscard]] const ComponentStyle* findOfKind(std::string_view variantName) const noexcept {
            const ComponentStyle* style = kind.isBuiltIn() ? theme.findComponentStyle(kind.getFullName(), variantName) : nullptr;
            return style != nullptr ? style : theme.findComponentStyle(kind.getKey(), variantName);
        }

        const ComponentStyle& defaults;
        const KindDescriptor& kind;
        const Theme& theme;
        std::string_view variant;
        std::span<const std::string> classes;
        const ComponentStyle* node;
    };

    // Resolves the node and each part that the kind names for a key, into storage that keeps its capacity. With an edge, the values that every layer gives that edge apply over the others, which gives the look a node appears from or disappears to.
    static void resolve(Context& context, const Layers& layers, std::span<const std::string> parts, StyleKey key, ResolvedStyle& out, std::optional<PartStyle::Edge> edge = std::nullopt);

    // Returns the color of a style value, taking a theme color role from the layers around the node.
    [[nodiscard]] static math::Color toColor(const Context& context, const Style::Color& color);
    [[nodiscard]] static math::Color toColor(const Context& context, const Paint& paint, Theme::Color fallback);

  private:
    static void applyPart(const ComponentStyle& style, std::string_view part, StyleKey key, StyleBlock& values);
    static void applyEdge(const PartStyle* style, std::optional<PartStyle::Edge> edge, StyleBlock& values);
    static void writeTransitions(const Context& context, const MotionStyle& motion, const MotionStyle* node, std::span<const StyleProperty> declared, ResolvedStyle::Part& part, ResolvedStyle& out);
    static void flatten(Context& context, const StyleBlock& values, ResolvedStyle::Part& out);
    static void writeProperties(const Context& context, const StyleBlock& values, std::span<const StyleProperty> declared, ResolvedStyle::Part& out);
    static void writeBackground(Context& context, const BoxStyle& box, float tint, ResolvedStyle::Part& out);
    static void writeEffects(const Context& context, const Effects& effects, ResolvedStyle::Part& out);
    static void writeBorder(const Context& context, const BoxStyle& box, ResolvedStyle::Part& out);
    static void writeShadows(const Context& context, const BoxStyle& box, const std::optional<Theme::Elevation>& elevation, ResolvedStyle::Part& out);
    [[nodiscard]] static graphics::Gradient toGradient(const Context& context, const Paint::Gradient& gradient);
    [[nodiscard]] static std::shared_ptr<const Style> makeTextRoles(const Context& context, const TextStyle& text);
};

} // namespace haylen::ui
