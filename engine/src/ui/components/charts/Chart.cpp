#include "ui/components/charts/Chart.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/BoxStyle.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Edges.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"

namespace haylen::ui {

void Chart::describe(KindBuilder<Chart>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Chart").parts({"plot"});
    builder.custom<&Chart::readSeries, &Chart::writeSeries>("series", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility});
    builder.property<&Chart::minimum>("minimum", {.invalidation = Invalidation::kPaint, .minimum = -kMaxValue, .maximum = kMaxValue, .flags = inspected});
    builder.property<&Chart::maximum>("maximum", {.invalidation = Invalidation::kPaint, .minimum = -kMaxValue, .maximum = kMaxValue, .flags = inspected});
    builder.property<&Chart::lineWidth>("lineWidth", {.invalidation = Invalidation::kPaint, .minimum = 0.5, .maximum = 32.0, .flags = {.animate = true, .inspect = true}});
    builder.property<&Chart::text>("text", {.invalidation = Invalidation::kAccessibility});
}

void Chart::completeProperties(const PropertyReader& reader) {
    if (minimum && maximum && *minimum >= *maximum) {
        reader.fail(reader.has("maximum") ? "maximum" : "minimum", "must leave \"maximum\" greater than \"minimum\"");
    }
}

void Chart::readSeries(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    if (value->size() > kMaxSeries) {
        reader.fail(name, "holds more than " + std::to_string(kMaxSeries) + " series");
    }

    std::vector<Series> parsed;
    std::set<std::string, std::less<>> ids;
    for (const core::Json& entry : *value) {
        if (!entry.is_object() || !entry.contains("id") || !entry.at("id").is_string() || !entry.contains("values") || !PropertyReader::isList(entry.at("values"))) {
            reader.fail(name, "must hold objects with an id and a list of values");
        }

        core::JsonValidator::requireKnownKeys(entry, {"id", "type", "values", "color"}, "\"chart.series\"");
        Series read{.id = entry.at("id").get<std::string>(), .type = SeriesType::Line, .values = {}, .color = std::nullopt};
        if (!ids.insert(read.id).second) {
            reader.fail(name, "uses the series id \"" + read.id + "\" more than once");
        }

        if (const auto type = entry.find("type"); type != entry.end()) {
            const auto found = type->is_string() ? std::ranges::find(kSeriesTypes, type->get<std::string>(), &std::pair<std::string_view, SeriesType>::first) : kSeriesTypes.end();
            if (found == kSeriesTypes.end()) {
                reader.fail(name, "has a \"type\" other than \"line\" or \"bar\"");
            }

            read.type = found->second;
        }

        const core::Json& values = entry.at("values");
        if (values.size() > kMaxValues) {
            reader.fail(name, "gives the series \"" + read.id + "\" more than " + std::to_string(kMaxValues) + " values");
        }

        read.values.reserve(values.size());
        for (const core::Json& number : values) {
            if (!number.is_number() || !(std::fabs(number.get<double>()) <= kMaxValue)) {
                reader.fail(name, "gives the series \"" + read.id + "\" a value that is not a number from -1e30 to 1e30");
            }

            read.values.push_back(core::JsonNumber::toFloat(number));
        }

        if (const auto color = entry.find("color"); color != entry.end()) {
            read.color = color->is_string() ? math::Color::parse(color->get<std::string>()) : std::nullopt;
            if (!read.color) {
                reader.fail(name, "gives the series \"" + read.id + "\" a color that is not a color such as \"#FF2E7D32\"");
            }
        }

        parsed.push_back(std::move(read));
    }

    series = std::move(parsed);
}

core::Json Chart::writeSeries(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Series& entry : series) {
        core::Json values = core::Json::array();
        for (const float number : entry.values) {
            values.push_back(PropertyWriter::toJson(number));
        }

        core::Json written{{"id", entry.id}, {"type", PropertyWriter::toChoice<SeriesType>(entry.type, kSeriesTypes)}, {"values", std::move(values)}};
        if (entry.color) {
            written["color"] = entry.color->toHex();
        }

        list.push_back(std::move(written));
    }

    return list;
}

// A chart fills the width it gets, and takes three rows of a list in height unless the app sizes it.
math::Vec2 Chart::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float row = context.getMetric(Theme::Metric::ListRowHeight);
    const float availableWidth = constraints.getAvailableWidth();
    return {availableWidth < Constraints::kUnbounded ? availableWidth : row * 6.0F, row * 3.0F};
}

void Chart::render(Context&, const math::Rect&) {}

// Bars draw first, so the lines lie over them, and the values run from the side the UI starts.
void Chart::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getContent();
    const ResolvedStyle::Part& frame = getPartStyle("plot");
    Surfaces::drawBox(painter, context, bounds, frame);

    const math::Rect plot = bounds.inset(frame.padding.value_or(math::Insets{}));
    if (plot.width <= 0.0F || plot.height <= 0.0F || getSlotCount() == 0) {
        return;
    }

    const Range range = getRange();
    paintBars(painter, context, plot, range);
    paintLines(painter, context, plot, range);
}

// Without a fixed end, the range reaches from the lowest to the highest value and always holds zero, so the bars grow from a baseline in view.
Chart::Range Chart::getRange() const noexcept {
    float low = 0.0F;
    float high = 0.0F;
    for (const Series& entry : series) {
        for (const float number : entry.values) {
            low = std::min(low, number);
            high = std::max(high, number);
        }
    }

    Range range{.low = minimum.value_or(low), .high = maximum.value_or(high)};
    if (range.high <= range.low) {
        range.high = range.low + 1.0F;
    }

    return range;
}

std::size_t Chart::getSlotCount() const noexcept {
    std::size_t count = 0;
    for (const Series& entry : series) {
        count = std::max(count, entry.values.size());
    }

    return count;
}

math::Color Chart::getColor(Context& context, std::size_t index) const {
    const Series& entry = series[index];
    return entry.color.value_or(context.getColor(kPalette[index % kPalette.size()]));
}

// The bars of one slot stand side by side across a share of its width, from the baseline to their values, with the corners away from the baseline rounded.
void Chart::paintBars(Painter& painter, Context& context, const math::Rect& plot, const Range& range) {
    const auto bars = static_cast<std::size_t>(std::ranges::count(series, SeriesType::Bar, &Series::type));
    if (bars == 0) {
        return;
    }

    const float slot = plot.width / static_cast<float>(getSlotCount());
    const float width = slot * kBarShare / static_cast<float>(bars);
    const float scale = plot.height / (range.high - range.low);
    const float baseline = plot.getBottom() - (std::clamp(0.0F, range.low, range.high) - range.low) * scale;
    std::size_t placed = 0;
    for (std::size_t index = 0; index < series.size(); ++index) {
        const Series& entry = series[index];
        if (entry.type != SeriesType::Bar) {
            continue;
        }

        const math::Color color = getColor(context, index);
        const float offset = slot * (1.0F - kBarShare) * 0.5F + width * static_cast<float>(placed);
        for (std::size_t value = 0; value < entry.values.size(); ++value) {
            const float top = plot.getBottom() - (std::clamp(entry.values[value], range.low, range.high) - range.low) * scale;
            const float radius = std::min(kBarRadius, width * 0.5F);
            const bool rising = top < baseline;
            const math::Rect laid{plot.x + slot * static_cast<float>(value) + offset, std::min(top, baseline), width, std::fabs(baseline - top)};
            if (laid.height > 0.0F) {
                const float upper = rising ? radius : 0.0F;
                const float lower = rising ? 0.0F : radius;
                painter.drawShape({.bounds = context.mirror(laid, plot), .radii = {upper, upper, lower, lower}, .color = color});
            }
        }

        ++placed;
    }
}

// The points of a line lie in the middle of their slots while bars share the plot, and otherwise reach from one side of the plot to the other.
void Chart::paintLines(Painter& painter, Context& context, const math::Rect& plot, const Range& range) {
    const std::size_t count = getSlotCount();
    const bool withBars = std::ranges::any_of(series, [](const Series& entry) { return entry.type == SeriesType::Bar; });
    const float slot = plot.width / static_cast<float>(withBars || count < 2 ? count : count - 1);
    const float start = withBars || count < 2 ? slot * 0.5F : 0.0F;
    const float scale = plot.height / (range.high - range.low);
    for (std::size_t index = 0; index < series.size(); ++index) {
        const Series& entry = series[index];
        if (entry.type != SeriesType::Line) {
            continue;
        }

        points.clear();
        for (std::size_t value = 0; value < entry.values.size(); ++value) {
            const float along = start + slot * static_cast<float>(value);
            const float x = context.isRightToLeft() ? plot.getRight() - along : plot.x + along;
            const float y = plot.getBottom() - (std::clamp(entry.values[value], range.low, range.high) - range.low) * scale;
            points.push_back({x, y});
        }

        painter.drawPolyline(points, {.width = lineWidth, .color = getColor(context, index)});
    }
}

bool Chart::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Image;
    element.label.assign(context.getText(text));
    return true;
}

// The plot is a panel of the theme with the padding that keeps the lines and bars off its edges.
void Chart::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Component::writeDefaultStyle(context, style);
    BoxStyle& plot = style.getPart("plot").getBase().box;
    plot.background = std::vector<Paint>{Paint(Theme::Color::Raised)};
    plot.radius = Corners::all(context.getMetric(Theme::Metric::CellRadius));
    plot.padding = Edges::all(context.getMetric(Theme::Metric::RowPadding) * 0.5F);
}

} // namespace haylen::ui
