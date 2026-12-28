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
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Scroller.hpp"
#include "ui/SidewaysScroll.hpp"

namespace haylen::ui {

class Painter;

// Draws series of numbers over a plot as lines, areas, bars, points and histograms, such as the frame times of a statistics window or the sales of each month. Lines, areas and bars share the slots of the plot, so the bars and the points of a line line up, points stand where their own coordinates place them, and histograms count their samples into bins of equal width. The range follows the values unless the app fixes its ends, axes and a legend name what the plot shows, and the person reads the values under the pointer, zooms with the wheel and pans with the wheel, the trackpad or a finger. The chart records its paint again only when what it shows changes, so live data costs one recording for each change and nothing in the frames between them.
class Chart final : public Component {
  public:
    enum class SeriesType : std::uint8_t {
        Line,
        Area,
        Bar,
        Scatter,
        Histogram,
    };

    // The zoom that the person chose with the wheel or the trackpad.
    struct Zoomed {
        static constexpr std::string_view kName = "zoom";

        double zoom = 1.0;

        static void describe(core::TypeBuilder<Zoomed>& type) {
            type.name("ChartZoomed").category(core::TypeDescriptor::Category::Event).field<&Zoomed::zoom>("zoom");
        }
    };

    static constexpr std::size_t kMaxSeries = 16;
    static constexpr std::size_t kMaxValues = 10000;
    static constexpr int kMaxBins = 1000;
    static constexpr double kMaxZoom = 1000.0;

    static void describe(KindBuilder<Chart>& builder);

    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override;
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;

  private:
    // A series of values for each slot, of points with their own coordinates, or of samples that a histogram counts into the bins it keeps.
    struct Series {
        std::string id;
        SeriesType type = SeriesType::Line;
        std::vector<float> values;
        std::vector<math::Vec2> points;
        std::vector<float> counts;
        TextValue text;
        std::optional<math::Color> color;
    };

    // The lower and upper ends of what an axis shows.
    struct Range {
        double low = 0.0;
        double high = 1.0;
    };

    // Where the parts of the chart lie: the legend along the top, the labels of the values on the side the UI starts, the labels of the slots along the bottom, the frame of the part `plot` and the plot inside its padding.
    struct Areas {
        math::Rect2D legend;
        math::Rect2D values;
        math::Rect2D labels;
        math::Rect2D frame;
        math::Rect2D plot;
    };

    // The marks of an axis: the value of the first one, the step between them and the decimals of their labels.
    struct Ticks {
        double first = 0.0;
        double step = 1.0;
        int decimals = 0;
    };

    // The colors that series without a color of their own take in turn.
    static constexpr std::array<Theme::Color, 5> kPalette{Theme::Color::Accent, Theme::Color::Success, Theme::Color::Warning, Theme::Color::Danger, Theme::Color::Information};

    // The multiples of a power of ten that the steps of the axes take.
    static constexpr std::array<double, 4> kNiceSteps{1.0, 2.0, 5.0, 10.0};
    static constexpr float kMaxValue = 1.0e30F;
    static constexpr float kBarShare = 0.7F;
    static constexpr float kBinShare = 0.92F;
    static constexpr float kBarRadius = 3.0F;
    static constexpr float kAreaAlpha = 0.25F;
    static constexpr float kPointScale = 1.5F;
    static constexpr float kPickRadius = 24.0F;
    static constexpr float kSlotSpacing = 64.0F;

    // The most of the plot that the labels at its ends take, on each side.
    static constexpr float kLabelShare = 0.25F;
    static constexpr float kValueSpacing = 32.0F;
    static constexpr int kMaxTicks = 1000;

    // How far the wheel travels in UI units to double the zoom.
    static constexpr double kZoomDoubling = 120.0;

    void readSeries(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeSeries(std::string_view name) const;
    void readValues(const PropertyReader& reader, std::string_view name, const core::Json& entry, Series& read) const;
    void readPoints(const PropertyReader& reader, std::string_view name, const core::Json& entry, Series& read) const;
    void readLabels(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeLabels(std::string_view name) const;

    void measureRanges();
    [[nodiscard]] static double getSpread(double value) noexcept;
    [[nodiscard]] bool hasType(SeriesType type) const noexcept;
    [[nodiscard]] bool isPointsOnly() const noexcept;
    [[nodiscard]] std::size_t getSlotCount() const noexcept;
    [[nodiscard]] std::size_t getPointCount() const noexcept;
    [[nodiscard]] std::size_t getStepCount() const noexcept;
    [[nodiscard]] std::pair<std::size_t, std::size_t> locatePoint(std::size_t point) const noexcept;
    [[nodiscard]] double getSlotCenter(std::size_t slot) const noexcept;
    [[nodiscard]] double getSlotWidth() const noexcept;
    [[nodiscard]] static std::optional<float> getSlotValue(const Series& entry, std::size_t slot) noexcept;
    [[nodiscard]] math::Color getColor(Context& context, std::size_t index) const;
    [[nodiscard]] static std::string_view getName(Context& context, const Series& entry);

    [[nodiscard]] Areas getAreas(Context& context, const math::Rect2D& bounds);

    // Returns the plot moved in from the ends that the first and the last label along it would pass, so both show whole.
    [[nodiscard]] math::Rect2D makeLabelRoom(Context& context, const Areas& areas) const;
    [[nodiscard]] float getValueLabelWidth(Context& context, float height);
    [[nodiscard]] static Ticks getTicks(const Range& shown, float length, float spacing) noexcept;
    [[nodiscard]] static int getTickCount(const Ticks& ticks, const Range& shown) noexcept;
    [[nodiscard]] double getContentWidth(const math::Rect2D& plot) const noexcept;
    [[nodiscard]] float toX(Context& context, const math::Rect2D& plot, double value) const;
    [[nodiscard]] double toValue(Context& context, const math::Rect2D& plot, float x) const;
    [[nodiscard]] float toY(const math::Rect2D& plot, double value) const noexcept;
    [[nodiscard]] static float toAlong(Context& context, const math::Rect2D& plot, float x);
    [[nodiscard]] Range getShownDomain(Context& context, const math::Rect2D& plot) const;
    [[nodiscard]] std::pair<std::size_t, std::size_t> getShownSlots(Context& context, const math::Rect2D& plot) const;
    [[nodiscard]] std::optional<std::size_t> findInspected(Context& context, const math::Rect2D& plot, math::Vec2 point) const;

    void followZoom(Context& context, const math::Rect2D& plot);
    void followPan(Context& context, const math::Rect2D& plot);
    void followPointer(Context& context, const math::Rect2D& plot);
    void followKeys(Context& context, const math::Rect2D& plot, FocusDirection direction);
    void inspect(std::optional<std::size_t> value);
    void reveal(Context& context, const math::Rect2D& plot, double value);

    void appendValue(std::string& out, double value) const;
    static void appendTick(std::string& out, double value, int places);
    void appendSlotLabel(Context& context, std::string& out, std::size_t slot) const;
    void writeTipLine(Context& context, std::string& out, std::size_t line) const;
    [[nodiscard]] std::size_t getTipLineCount() const noexcept;
    [[nodiscard]] std::optional<std::size_t> getTipSeries(std::size_t line) const noexcept;

    void paintLegend(Painter& painter, Context& context, const math::Rect2D& area);
    void paintValueAxis(Painter& painter, Context& context, const Areas& areas);
    void paintSlotAxis(Painter& painter, Context& context, const Areas& areas);
    void paintAreas(Painter& painter, Context& context, const math::Rect2D& plot);
    void paintBars(Painter& painter, Context& context, const math::Rect2D& plot);
    [[nodiscard]] static float roundLength(float length, float density) noexcept;
    void paintLines(Painter& painter, Context& context, const math::Rect2D& plot);
    void paintPoints(Painter& painter, Context& context, const math::Rect2D& plot);
    void collectLine(Context& context, const math::Rect2D& plot, const Series& entry);
    void paintGuide(Painter& painter, Context& context, const math::Rect2D& plot);
    void paintTip(Painter& painter, Context& context, const math::Rect2D& bounds, const math::Rect2D& plot);

    std::vector<Series> series;
    std::vector<TextValue> labels;
    std::optional<float> minimum;
    std::optional<float> maximum;
    float lineWidth = 2.0F;
    int bins = 10;
    int decimals = 2;
    double zoom = 1.0;
    bool axes = false;
    bool legend = false;
    TextValue text;

    // The values along the plot and up it, which change only with the properties.
    Range domain;
    Range range;

    // The zoom that the offset of the pan was measured at, the zoom that the wheel shows, and the place along the plot that stays in place while the zoom changes, which is the place under the pointer for the wheel and the middle of the plot otherwise.
    double shownZoom = 1.0;
    double wheelZoom = 1.0;
    std::optional<float> zoomAnchor;

    SidewaysScroll pan;
    Scroller zoomWheel;

    // The slot, bin or point that the values show for, and whether a tap or the arrows keep it shown once the pointer leaves.
    std::optional<std::size_t> inspected;
    bool pinned = false;

    // Whether the last frame drew the plot from right to left, which turns the arrows around.
    bool drawnRightToLeft = false;
    float paintedOffset = 0.0F;
    double paintedZoom = 1.0;

    // Where the plot drew last, which tells the gestures of a press before the frame draws.
    math::Rect2D drawnPlot;

    // The width of the labels of the values, and the height of the plot, the ends of the range and the line of the captions that it was measured for.
    float valueLabelWidth = 0.0F;
    std::array<double, 4> measuredLabels{};

    // The points of a line or an area while they paint, whose storage the next recording reuses.
    std::vector<math::Vec2> points;
    std::vector<math::Vec2> outline;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Chart::SeriesType> : EnumTable<haylen::ui::Chart::SeriesType> {
    static constexpr std::array<Entry, 5> kNames{{{"line", Value::Line}, {"area", Value::Area}, {"bar", Value::Bar}, {"scatter", Value::Scatter}, {"histogram", Value::Histogram}}};
};

} // namespace haylen::core
