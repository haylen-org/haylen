#pragma once

#include <array>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/motion/MotionStyle.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/PartStyle.hpp"
#include "haylen/ui/style/Polygon.hpp"

namespace haylen::ui {

// Reads the tables of styles into their typed values once, so a node that paints reads plain members. Every error names the property that holds the style and the key inside it, with the messages of `PropertyReader`.
class StyleReader final {
  public:
    // Reads a style table at the path of the property that holds it, such as `button.style`.
    static void read(const core::Json& value, std::string_view path, ComponentStyle& style);

    // Parses a color of the style grammar: a color such as `#FF2E7D32`, `#F80` or `oklch(0.7 0.15 250)`, a table `{r, g, b, a}` from 0 to 1, the name of a theme color role or a color of the palette, and answers nothing for any other value.
    [[nodiscard]] static std::optional<Style::Color> parseColor(const core::Json& value);

    // The word of a transition of no motion, of a border without sides and of a box without a polygon, and the backdrop of the plain glass.
    static constexpr std::string_view kNone = "none";
    static constexpr std::string_view kGlass = "glass";

    // The keys of a style table that hold values, in the order the docs list them.
    static constexpr std::array<std::string_view, 33> kValueKeys{
        "background", "border", "borderAlign", "radius", "cornerShape", "polygon", "shadows", "elevation", "outline", "padding", "margin", "width", "height", "minWidth", "maxWidth", "minHeight", "maxHeight", "color", "font", "size", "bold", "italic", "opacity", "tint", "transform", "transition", "transitions", "filter", "backdrop", "blendMode", "mask", "clip", "properties",
    };

    // Reads a transition: `none`, a number of seconds, a duration or a spring of the theme such as "motion.short" or "motion.snappy", or a table with its `duration`, `delay`, `easing` or `spring` and `motion`, where the table of `transition` may also name the `properties` it moves. The key names the value in the errors.
    [[nodiscard]] static Transition readTransition(const PropertyReader& reader, std::string_view key, const core::Json& value);

    // The keys of the top of a style table that set the theme roles of the node and of the nodes inside it.
    static constexpr std::array<std::string_view, 5> kRoleKeys{"colors", "metrics", "fonts", "surfaces", "sounds"};

  private:
    static constexpr std::string_view kVertexProblem = "must list its \"vertices\" as tables with the shares \"x\" and \"y\" of the box and an optional \"rounding\" and \"smoothing\"";
    static constexpr std::string_view kColorProblem = "must be a color such as \"#FF2E7D32\", \"oklch(0.7 0.15 250)\" or {r = 1, g = 0.5, b = 0, a = 1}, a theme color such as \"accent\", or a color of the palette of the theme such as \"palette.ocean\"";

    // Reads the values and the blocks of a part, or of the node when the style is given, whose other keys are parts.
    static void readPart(const core::Json& table, const std::string& path, PartStyle& part, ComponentStyle* style);
    static void readValues(PropertyReader& reader, StyleBlock& block);
    static void readBox(PropertyReader& reader, BoxStyle& box);
    // Reads the values of the style properties of a kind, each a color or a number by its name, which the style checks against the kind once it knows it.
    static void readProperties(PropertyReader& reader, std::vector<StyleBlock::PropertyValue>& properties);
    static void readText(PropertyReader& reader, TextStyle& text);
    static void readEffects(PropertyReader& reader, Effects& effects);
    static void readTransform(const PropertyReader& reader, const core::Json& value, Effects& effects);
    [[nodiscard]] static float readTransformNumber(const PropertyReader& reader, const core::Json& value, std::string_view name, float fallback);
    static void readMotion(PropertyReader& reader, MotionStyle& motion);
    static void setTransition(MotionStyle& motion, std::string_view name, const Transition& transition);
    static void readEdge(const core::Json& value, const std::string& path, PartStyle::Edge edge, PartStyle& part);
    [[nodiscard]] static Transition readTransitionText(const PropertyReader& reader, std::string_view key, const std::string& text);
    [[nodiscard]] static Theme::Bezier readEasing(const PropertyReader& reader, std::string_view key, const core::Json& value, Transition& transition);
    [[nodiscard]] static Theme::SpringValues readSpring(const PropertyReader& reader, std::string_view key, const core::Json& value, Transition& transition);
    [[nodiscard]] static float readSeconds(const PropertyReader& reader, std::string_view key, const core::Json& value, std::optional<Theme::Duration>& token);
    [[nodiscard]] static bool isEdgeKey(std::string_view key) noexcept;
    [[nodiscard]] static std::vector<Effects::FilterFunction> readFilter(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static Effects::FilterFunction readFilterFunction(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static graphics2d::BlurMap2D readBlurMap(const PropertyReader& reader, std::string_view key, const core::Json& value, std::string& image);
    [[nodiscard]] static std::vector<graphics2d::BlurMap2D::Stop> readBlurStops(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static Effects::Backdrop readBackdrop(const PropertyReader& reader, const core::Json& value);
    [[nodiscard]] static Effects::Mask readMask(const PropertyReader& reader, const core::Json& value);

    [[nodiscard]] static bool isValueKey(std::string_view key) noexcept;
    [[nodiscard]] static bool isRoleKey(std::string_view key) noexcept;
    [[nodiscard]] static Style::Color requireColor(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static std::optional<math::Color> parseColorText(std::string_view text) noexcept;
    [[nodiscard]] static std::optional<math::Color> parseOklch(std::string_view text) noexcept;
    [[nodiscard]] static std::vector<Paint> readPaints(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static Paint readPaint(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static Paint::Gradient readGradient(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static math::Vec2 readPair(const PropertyReader& reader, std::string_view key, const core::Json& value, std::string_view what);
    static void readBorder(const PropertyReader& reader, std::string_view key, const core::Json& value, BoxStyle::Border& border);
    [[nodiscard]] static BorderSide readSide(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static Corners readCorners(const PropertyReader& reader, std::string_view key, const core::Json& value, std::span<std::optional<Theme::Length>, 4> tokens);
    [[nodiscard]] static Corners::Corner readCorner(const PropertyReader& reader, std::string_view key, const core::Json& value, std::optional<Theme::Length>& token);
    [[nodiscard]] static std::optional<float> readRadius(const core::Json& value, bool& percent) noexcept;
    static void readCornerShape(PropertyReader& reader, BoxStyle& box);
    [[nodiscard]] static Polygon readPolygon(const PropertyReader& reader, const core::Json& value);
    [[nodiscard]] static Polygon::Description readPolygonEnd(const PropertyReader& reader, const core::Json& value);
    [[nodiscard]] static math::RoundedPolygon2D::Vertex readVertex(const PropertyReader& reader, const core::Json& value);
    [[nodiscard]] static std::vector<Shadow> readShadows(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static BoxStyle::Outline readOutline(const PropertyReader& reader, std::string_view key, const core::Json& value);
    [[nodiscard]] static Edges readEdges(const PropertyReader& reader, std::string_view key, const core::Json& value, bool negative, std::span<std::optional<Theme::Length>, 4> tokens);
    [[nodiscard]] static float readEdge(const PropertyReader& reader, std::string_view key, const core::Json& value, std::pair<std::string_view, std::string_view> names, std::string_view problem, float minimum, std::optional<Theme::Length>& token);
    [[nodiscard]] static float readLength(const PropertyReader& reader, std::string_view key, const core::Json& value, std::string_view problem, float minimum, std::optional<Theme::Length>& token);
    [[nodiscard]] static float readElevation(const PropertyReader& reader, const core::Json& value);
    [[nodiscard]] static std::span<std::optional<Theme::Length>, 4> slots(BoxStyle& box, BoxStyle::Slot first) noexcept;
    [[nodiscard]] static float readNumber(const PropertyReader& reader, std::string_view key, const core::Json& value, std::string_view problem, float minimum);
    [[nodiscard]] static graphics2d::Box2D::BorderStyle readBorderStyle(const PropertyReader& reader, std::string_view key, const core::Json& value);
    static void requireKeys(const PropertyReader& reader, std::string_view key, const core::Json& value, std::initializer_list<std::string_view> known);
};

} // namespace haylen::ui
