#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/style/BoxStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Edges.hpp"
#include "haylen/ui/style/Effects.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "haylen/ui/style/StyleBlock.hpp"

namespace haylen::ui {

// Writes the values of a style block as a style table writes them, which `StyleReader` reads back into the same values, so the tools show a style in the words of the app: the names of theme colors and tokens stay names, and a value that a block leaves unset stays out.
class StyleWriter final {
  public:
    // Returns a table with every value that the block sets, under its key of `StyleReader::kValueKeys`.
    [[nodiscard]] static core::Json write(const StyleBlock& block);

  private:
    static void writeBox(const BoxStyle& box, core::Json& out);
    static void writeText(const TextStyle& text, core::Json& out);
    static void writeEffects(const Effects& effects, core::Json& out);
    static void writeMotion(const MotionStyle& motion, core::Json& out);
    static void writeProperties(const std::vector<StyleBlock::PropertyValue>& properties, core::Json& out);
    [[nodiscard]] static core::Json writeColor(const Style::Color& color);
    [[nodiscard]] static core::Json writeLiteral(math::Color color);
    [[nodiscard]] static core::Json writePaint(const Paint& paint);
    [[nodiscard]] static core::Json writeGradient(const Paint::Gradient& gradient);
    [[nodiscard]] static core::Json writePolygon(const Polygon& polygon);
    [[nodiscard]] static core::Json writePolygonEnd(const Polygon::Description& polygon);
    [[nodiscard]] static core::Json writeBorder(const BoxStyle::Border& border);
    [[nodiscard]] static core::Json writeSide(const BorderSide& side);
    [[nodiscard]] static core::Json writeCorners(const Corners& corners, std::span<const std::optional<Theme::Length>, 4> tokens);
    [[nodiscard]] static core::Json writeCorner(const Corners::Corner& corner, const std::optional<Theme::Length>& token);
    [[nodiscard]] static core::Json writeRadius(float radius, bool percent);
    [[nodiscard]] static core::Json writeEdges(const Edges& edges, std::span<const std::optional<Theme::Length>, 4> tokens);
    [[nodiscard]] static core::Json writeLength(float length, const std::optional<Theme::Length>& token);
    [[nodiscard]] static core::Json writeOutline(const BoxStyle::Outline& outline);
    [[nodiscard]] static core::Json writeTransition(const Transition& transition);
    [[nodiscard]] static core::Json writeFilter(std::span<const Effects::FilterFunction> functions);
    [[nodiscard]] static core::Json writeBlurMap(const graphics2d::BlurMap2D& map, std::string_view image);
    [[nodiscard]] static core::Json writeBackdrop(const Effects::Backdrop& backdrop);
    [[nodiscard]] static core::Json writeMask(const Effects::Mask& mask);
    [[nodiscard]] static std::span<const std::optional<Theme::Length>, 4> slots(const BoxStyle& box, BoxStyle::Slot first) noexcept;
    [[nodiscard]] static std::string toMotionName(std::string_view name);
};

} // namespace haylen::ui
