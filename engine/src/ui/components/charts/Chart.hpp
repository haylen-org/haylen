#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class Painter;

// Draws series of numbers as lines and bars over a plot, such as the frame times of a statistics window. The values of every series share the slots of the plot, so the bars and the points of a line line up, and the range follows the values unless the app fixes its ends. The chart records its paint again only when its values change, so live data costs one recording for each change and nothing in the frames between them.
class Chart final : public Component {
  public:
    enum class SeriesType : std::uint8_t {
        Line,
        Bar,
    };

    static constexpr std::size_t kMaxSeries = 16;
    static constexpr std::size_t kMaxValues = 10000;

    static void describe(KindBuilder<Chart>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;

  private:
    struct Series {
        std::string id;
        SeriesType type = SeriesType::Line;
        std::vector<float> values;
        std::optional<math::Color> color;
    };

    // The lower and upper ends of the values that the plot shows.
    struct Range {
        float low = 0.0F;
        float high = 1.0F;
    };

    // The colors that series without a color of their own take in turn.
    static constexpr std::array<Theme::Color, 5> kPalette{Theme::Color::Accent, Theme::Color::Success, Theme::Color::Warning, Theme::Color::Danger, Theme::Color::Information};
    static constexpr float kMaxValue = 1.0e30F;
    static constexpr float kBarShare = 0.7F;
    static constexpr float kBarRadius = 3.0F;

    void readSeries(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeSeries(std::string_view name) const;

    [[nodiscard]] Range getRange() const noexcept;
    [[nodiscard]] std::size_t getSlotCount() const noexcept;
    [[nodiscard]] math::Color getColor(Context& context, std::size_t index) const;
    void paintBars(Painter& painter, Context& context, const math::Rect& plot, const Range& range);
    void paintLines(Painter& painter, Context& context, const math::Rect& plot, const Range& range);

    std::vector<Series> series;
    std::optional<float> minimum;
    std::optional<float> maximum;
    float lineWidth = 2.0F;
    TextValue text;

    // The points of the line that paints, whose storage the next recording reuses.
    std::vector<math::Vec2> points;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Chart::SeriesType> : EnumTable<haylen::ui::Chart::SeriesType> {
    static constexpr std::array<Entry, 2> kNames{{{"line", Value::Line}, {"bar", Value::Bar}}};
};

} // namespace haylen::core
