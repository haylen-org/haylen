#include "ui/components/charts/Chart.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/BoxStyle.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Edges.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Chart::describe(KindBuilder<Chart>& builder) {
    const core::TypeDescriptor::Flags inspectable{.inspect = true};
    builder.name("Chart").parts({"plot", "tooltip"});
    builder.event<Zoomed>();
    builder.custom<&Chart::readSeries, &Chart::writeSeries>("series", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility});
    builder.custom<&Chart::readLabels, &Chart::writeLabels>("labels", {.invalidation = Invalidation::kPaint});
    builder.property<&Chart::minimum>("minimum", {.invalidation = Invalidation::kPaint, .minimum = -kMaxValue, .maximum = kMaxValue, .flags = inspectable});
    builder.property<&Chart::maximum>("maximum", {.invalidation = Invalidation::kPaint, .minimum = -kMaxValue, .maximum = kMaxValue, .flags = inspectable});
    builder.property<&Chart::lineWidth>("lineWidth", {.invalidation = Invalidation::kPaint, .minimum = 0.5, .maximum = 32.0, .flags = {.animate = true, .inspect = true}});
    builder.property<&Chart::bins>("bins", {.invalidation = Invalidation::kPaint, .minimum = 1, .maximum = kMaxBins, .flags = inspectable});
    builder.property<&Chart::decimals>("decimals", {.invalidation = Invalidation::kPaint, .minimum = 0, .maximum = Typography::kMaxDecimals, .flags = inspectable});
    builder.property<&Chart::zoom>("zoom", {.invalidation = Invalidation::kPaint, .minimum = 1.0, .maximum = kMaxZoom, .flags = {.animate = true, .inspect = true}, .player = true});
    builder.property<&Chart::axes>("axes", {.invalidation = Invalidation::kLayout, .flags = inspectable});
    builder.property<&Chart::legend>("legend", {.invalidation = Invalidation::kLayout, .flags = inspectable});
    builder.property<&Chart::text>("text", {.invalidation = Invalidation::kAccessibility});
}

// The ranges follow the values and the histograms count their samples again, and the values that the person inspects stay only while their slot or point remains.
void Chart::completeProperties(const PropertyReader& reader) {
    if (minimum && maximum && *minimum >= *maximum) {
        reader.fail(reader.has("maximum") ? "maximum" : "minimum", "must leave \"maximum\" greater than \"minimum\"");
    }

    measureRanges();
    const std::size_t count = isPointsOnly() ? getPointCount() : getSlotCount();
    if (inspected && *inspected >= count) {
        inspected.reset();
        pinned = false;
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
        if (!entry.is_object() || !entry.contains("id") || !entry.at("id").is_string()) {
            reader.fail(name, "must hold objects with an id and a list of values");
        }

        Series read{.id = entry.at("id").get<std::string>(), .type = SeriesType::Line, .values = {}, .points = {}, .counts = {}, .text = {}, .color = std::nullopt};
        if (!ids.insert(read.id).second) {
            reader.fail(name, "uses the series id \"" + read.id + "\" more than once");
        }

        if (const auto type = entry.find("type"); type != entry.end()) {
            const std::optional<SeriesType> named = type->is_string() ? core::EnumNames<SeriesType>::fromName(type->get<std::string>()) : std::nullopt;
            if (!named) {
                reader.fail(name, "has a \"type\" other than \"line\", \"area\", \"bar\", \"scatter\" or \"histogram\"");
            }

            read.type = *named;
        }

        if (read.type == SeriesType::Scatter) {
            core::JsonValidator::requireKnownKeys(entry, {"id", "type", "points", "text", "color"}, "\"chart.series\"");
            readPoints(reader, name, entry, read);
        } else {
            core::JsonValidator::requireKnownKeys(entry, {"id", "type", "values", "text", "color"}, "\"chart.series\"");
            readValues(reader, name, entry, read);
        }

        if (const auto label = entry.find("text"); label != entry.end()) {
            read.text = TextValue::fromJson(*label, reader.getQualifiedName(name));
        }

        if (const auto color = entry.find("color"); color != entry.end()) {
            read.color = color->is_string() ? math::Color::parse(color->get<std::string>()) : std::nullopt;
            if (!read.color) {
                reader.fail(name, "gives the series \"" + read.id + "\" a color that is not a color such as \"#FF2E7D32\"");
            }
        }

        parsed.push_back(std::move(read));
    }

    // The bins of a histogram lie along its samples, which match no slots of the values of other types.
    const auto histograms = std::ranges::count(parsed, SeriesType::Histogram, &Series::type);
    if (histograms > 0 && histograms != std::ssize(parsed)) {
        reader.fail(name, "mixes series of the type \"histogram\" with series of other types");
    }

    series = std::move(parsed);
}

void Chart::readValues(const PropertyReader& reader, std::string_view name, const core::Json& entry, Series& read) const {
    const auto values = entry.find("values");
    if (values == entry.end() || !PropertyReader::isList(*values)) {
        reader.fail(name, "must hold objects with an id and a list of values");
    }

    if (values->size() > kMaxValues) {
        reader.fail(name, "gives the series \"" + read.id + "\" more than " + std::to_string(kMaxValues) + " values");
    }

    read.values.reserve(values->size());
    for (const core::Json& number : *values) {
        if (!number.is_number() || !(std::fabs(number.get<double>()) <= kMaxValue)) {
            reader.fail(name, "gives the series \"" + read.id + "\" a value that is not a number from -1e30 to 1e30");
        }

        read.values.push_back(core::JsonNumber::toFloat(number));
    }
}

void Chart::readPoints(const PropertyReader& reader, std::string_view name, const core::Json& entry, Series& read) const {
    const auto listed = entry.find("points");
    if (listed == entry.end() || !PropertyReader::isList(*listed)) {
        reader.fail(name, "gives the series of points \"" + read.id + "\" no list of points");
    }

    if (listed->size() > kMaxValues) {
        reader.fail(name, "gives the series \"" + read.id + "\" more than " + std::to_string(kMaxValues) + " points");
    }

    read.points.reserve(listed->size());
    for (const core::Json& point : *listed) {
        const bool numbers = point.is_object() && point.contains("x") && point.at("x").is_number() && point.contains("y") && point.at("y").is_number();
        if (!numbers || !(std::fabs(point.at("x").get<double>()) <= kMaxValue) || !(std::fabs(point.at("y").get<double>()) <= kMaxValue)) {
            reader.fail(name, "gives the series \"" + read.id + "\" a point without the numbers \"x\" and \"y\" from -1e30 to 1e30");
        }

        core::JsonValidator::requireKnownKeys(point, {"x", "y"}, "\"chart.series.points\"");
        read.points.push_back({core::JsonNumber::toFloat(point.at("x")), core::JsonNumber::toFloat(point.at("y"))});
    }
}

core::Json Chart::writeSeries(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Series& entry : series) {
        core::Json written{{"id", entry.id}, {"type", PropertyWriter::toChoice(entry.type)}, {"text", PropertyWriter::toJson(entry.text)}};
        if (entry.type == SeriesType::Scatter) {
            core::Json coordinates = core::Json::array();
            for (const math::Vec2& point : entry.points) {
                coordinates.push_back({{"x", PropertyWriter::toJson(point.x)}, {"y", PropertyWriter::toJson(point.y)}});
            }

            written["points"] = std::move(coordinates);
        } else {
            core::Json values = core::Json::array();
            for (const float number : entry.values) {
                values.push_back(PropertyWriter::toJson(number));
            }

            written["values"] = std::move(values);
        }

        if (entry.color) {
            written["color"] = entry.color->toHex();
        }

        list.push_back(std::move(written));
    }

    return list;
}

void Chart::readLabels(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    if (value->size() > kMaxValues) {
        reader.fail(name, "holds more than " + std::to_string(kMaxValues) + " labels");
    }

    std::vector<TextValue> parsed;
    parsed.reserve(value->size());
    for (const core::Json& label : *value) {
        parsed.push_back(TextValue::fromJson(label, reader.getQualifiedName(name)));
    }

    labels = std::move(parsed);
}

core::Json Chart::writeLabels(std::string_view) const {
    core::Json list = core::Json::array();
    for (const TextValue& label : labels) {
        list.push_back(PropertyWriter::toJson(label));
    }

    return list;
}

// The plot runs along the slots of the values, the coordinates of the points or the samples of the histograms, and up from the lowest to the highest value, which holds zero for bars, areas and histograms, so they grow from a baseline in view. Every histogram counts its samples into the same bins of equal width, the last of which holds the highest sample.
void Chart::measureRanges() {
    const bool histogram = hasType(SeriesType::Histogram);
    double low = std::numeric_limits<double>::infinity();
    double high = -std::numeric_limits<double>::infinity();
    if (histogram) {
        for (const Series& entry : series) {
            for (const float sample : entry.values) {
                low = std::min(low, static_cast<double>(sample));
                high = std::max(high, static_cast<double>(sample));
            }
        }
    } else if (getSlotCount() > 0) {
        const auto count = static_cast<double>(getSlotCount());
        const bool centered = hasType(SeriesType::Bar) || count < 2.0;
        low = centered ? -0.5 : 0.0;
        high = centered ? count - 0.5 : count - 1.0;
    }

    for (const Series& entry : series) {
        for (const math::Vec2& point : entry.points) {
            low = std::min(low, static_cast<double>(point.x));
            high = std::max(high, static_cast<double>(point.x));
        }
    }

    if (!(low <= high)) {
        low = 0.0;
        high = 1.0;
    } else if (low == high) {
        const double spread = getSpread(low);
        low -= spread * 0.5;
        high += spread * 0.5;
    }

    domain = {.low = low, .high = high};
    const double binWidth = getSlotWidth();
    for (Series& entry : series) {
        if (entry.type != SeriesType::Histogram) {
            continue;
        }

        entry.counts.assign(static_cast<std::size_t>(bins), 0.0F);
        for (const float sample : entry.values) {
            const auto bin = static_cast<std::size_t>((static_cast<double>(sample) - domain.low) / binWidth);
            entry.counts[std::min(bin, entry.counts.size() - 1)] += 1.0F;
        }
    }

    const bool fromZero = histogram || hasType(SeriesType::Bar) || hasType(SeriesType::Area);
    double bottom = fromZero ? 0.0 : std::numeric_limits<double>::infinity();
    double top = fromZero ? 0.0 : -std::numeric_limits<double>::infinity();
    for (const Series& entry : series) {
        const std::vector<float>& numbers = histogram ? entry.counts : entry.values;
        for (const float number : numbers) {
            bottom = std::min(bottom, static_cast<double>(number));
            top = std::max(top, static_cast<double>(number));
        }

        for (const math::Vec2& point : entry.points) {
            bottom = std::min(bottom, static_cast<double>(point.y));
            top = std::max(top, static_cast<double>(point.y));
        }
    }

    if (!(bottom <= top)) {
        bottom = 0.0;
        top = 0.0;
    }

    range = {.low = minimum ? static_cast<double>(*minimum) : bottom, .high = maximum ? static_cast<double>(*maximum) : top};
    if (range.high <= range.low) {
        range.high = range.low + getSpread(range.low);
    }
}

// Values far from zero, such as a time in nanoseconds, take a range wide enough for the precision of a number of that size.
double Chart::getSpread(double value) noexcept {
    return std::max(1.0, std::fabs(value) * 1.0e-6);
}

bool Chart::hasType(SeriesType type) const noexcept {
    return std::ranges::find(series, type, &Series::type) != series.end();
}

bool Chart::isPointsOnly() const noexcept {
    return !series.empty() && std::ranges::count(series, SeriesType::Scatter, &Series::type) == std::ssize(series);
}

// A histogram has its bins for slots, and the values of the other types one slot each.
std::size_t Chart::getSlotCount() const noexcept {
    if (hasType(SeriesType::Histogram)) {
        return static_cast<std::size_t>(bins);
    }

    std::size_t count = 0;
    for (const Series& entry : series) {
        count = std::max(count, entry.values.size());
    }

    return count;
}

std::size_t Chart::getPointCount() const noexcept {
    std::size_t count = 0;
    for (const Series& entry : series) {
        count += entry.points.size();
    }

    return count;
}

// Returns the series and the place in it of a point counted through the points of every series in order.
std::pair<std::size_t, std::size_t> Chart::locatePoint(std::size_t point) const noexcept {
    std::size_t remaining = point;
    for (std::size_t index = 0; index < series.size(); ++index) {
        if (remaining < series[index].points.size()) {
            return {index, remaining};
        }

        remaining -= series[index].points.size();
    }

    return {0, 0};
}

double Chart::getSlotCenter(std::size_t slot) const noexcept {
    const auto place = static_cast<double>(slot);
    return hasType(SeriesType::Histogram) ? domain.low + (place + 0.5) * getSlotWidth() : place;
}

double Chart::getSlotWidth() const noexcept {
    return hasType(SeriesType::Histogram) ? (domain.high - domain.low) / static_cast<double>(bins) : 1.0;
}

std::optional<float> Chart::getSlotValue(const Series& entry, std::size_t slot) noexcept {
    if (entry.type == SeriesType::Scatter) {
        return std::nullopt;
    }

    const std::vector<float>& numbers = entry.type == SeriesType::Histogram ? entry.counts : entry.values;
    return slot < numbers.size() ? std::optional<float>(numbers[slot]) : std::nullopt;
}

math::Color Chart::getColor(Context& context, std::size_t index) const {
    const Series& entry = series[index];
    return entry.color.value_or(context.getColor(kPalette[index % kPalette.size()]));
}

std::string_view Chart::getName(Context& context, const Series& entry) {
    return entry.text.isEmpty() ? std::string_view(entry.id) : context.getText(entry.text);
}

// A chart fills the width it gets, and takes three rows of a list in height for its plot, with a line of captions for the legend and another for the labels of the slots, unless the app sizes it.
math::Vec2 Chart::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float row = context.getMetric(Theme::Metric::ListRowHeight);
    const float line = Typography::getLineHeight(context, Theme::Font::Caption) + context.getLength(Theme::Length::SpaceSmall);
    const float availableWidth = constraints.getAvailableWidth();
    const float height = row * 3.0F + (legend ? line : 0.0F) + (axes ? line : 0.0F);
    return {availableWidth < Constraints::kUnbounded ? availableWidth : row * 6.0F, height};
}

// The legend takes a line of captions along the top, the labels of the values the side the UI starts on, the labels of the slots a line along the bottom, and the frame of the plot the rest.
Chart::Areas Chart::getAreas(Context& context, const math::Rect2D& bounds) {
    const float line = Typography::getLineHeight(context, Theme::Font::Caption);
    const float gap = context.getLength(Theme::Length::SpaceSmall);
    const math::Insets padding = getPartStyle("plot").padding.value_or(math::Insets{});
    const float top = bounds.y + (legend ? line + gap : 0.0F);
    const float bottom = std::max(top, bounds.getBottom() - (axes ? line + gap : 0.0F));
    const float side = axes ? getValueLabelWidth(context, bottom - top - padding.top - padding.bottom) + gap : 0.0F;

    Areas areas;
    areas.legend = {bounds.x, bounds.y, bounds.width, legend ? line : 0.0F};
    areas.values = context.mirror({bounds.x, top, std::max(0.0F, side - gap), bottom - top}, bounds);
    areas.frame = context.mirror({bounds.x + side, top, std::max(0.0F, bounds.width - side), bottom - top}, bounds);
    areas.labels = {areas.frame.x, bottom + gap, areas.frame.width, axes ? line : 0.0F};
    areas.plot = areas.frame.inset(padding);
    if (axes && areas.plot.width > 0.0F && (isPointsOnly() ? getPointCount() : getSlotCount()) > 0) {
        areas.plot = makeLabelRoom(context, areas);
    }

    return areas;
}

// The ends are those of the whole range, so the plot keeps its place while a zoom moves the labels along it.
math::Rect2D Chart::makeLabelRoom(Context& context, const Areas& areas) const {
    const math::Rect2D& plot = areas.plot;
    std::string& first = context.getFrameText();
    std::string& last = context.getFrameText();
    double from = 0.0;
    double to = 0.0;
    if (isPointsOnly() || hasType(SeriesType::Histogram)) {
        const Ticks ticks = getTicks(domain, plot.width, kSlotSpacing);
        from = ticks.first;
        to = ticks.first + ticks.step * std::max(0, getTickCount(ticks, domain) - 1);
        appendTick(first, from, ticks.decimals);
        appendTick(last, to, ticks.decimals);
    } else {
        const std::size_t end = getSlotCount() - 1;
        from = getSlotCenter(0);
        to = getSlotCenter(end);
        appendSlotLabel(context, first, 0);
        appendSlotLabel(context, last, end);
    }

    // The start lies on the right of a right-to-left chart, and the padding of the plot is room for a label too.
    const bool rightToLeft = context.isRightToLeft();
    const double perUnit = static_cast<double>(plot.width) / (domain.high - domain.low);
    const float left = plot.x - areas.frame.x;
    const float right = areas.frame.getRight() - plot.getRight();
    const float most = plot.width * kLabelShare;
    // clang-format off
    const auto getRoom = [&](std::string_view label, float padded, double along) {
        const float half = Typography::measure(context, Theme::Font::Caption, label).x * 0.5F;
        return std::clamp(half - padded - static_cast<float>(along * perUnit), 0.0F, most);
    };
    // clang-format on

    const float start = getRoom(first, rightToLeft ? right : left, from - domain.low);
    const float end = getRoom(last, rightToLeft ? left : right, domain.high - to);
    return plot.inset(rightToLeft ? math::Insets{end, 0.0F, start, 0.0F} : math::Insets{start, 0.0F, end, 0.0F});
}

// The labels of the values are measured again only when the height of the plot, the range or the size of the captions changes.
float Chart::getValueLabelWidth(Context& context, float height) {
    const std::array<double, 4> measured{height, range.low, range.high, Typography::getLineHeight(context, Theme::Font::Caption)};
    if (measured == measuredLabels) {
        return valueLabelWidth;
    }

    measuredLabels = measured;
    const Ticks ticks = getTicks(range, height, kValueSpacing);
    float widest = 0.0F;
    for (int index = 0; index < getTickCount(ticks, range); ++index) {
        std::string& shown = context.getFrameText();
        appendTick(shown, ticks.first + ticks.step * index, ticks.decimals);
        widest = std::max(widest, Typography::measure(context, Theme::Font::Caption, shown).x);
    }

    valueLabelWidth = widest;
    return widest;
}

// The marks lie on whole multiples of a step of one, two or five times a power of ten, the shortest whose marks lie at least `spacing` apart along `length`.
Chart::Ticks Chart::getTicks(const Range& shown, float length, float spacing) noexcept {
    const double rough = (shown.high - shown.low) * static_cast<double>(spacing) / std::max(1.0, static_cast<double>(length));
    const double magnitude = std::pow(10.0, std::floor(std::log10(rough)));
    const auto nice = std::ranges::find_if(kNiceSteps, [&](double multiple) { return multiple * magnitude >= rough; });
    const double step = (nice != kNiceSteps.end() ? *nice : kNiceSteps.back()) * magnitude;
    const int places = step >= 1.0 ? 0 : std::min(Typography::kMaxDecimals, static_cast<int>(std::ceil(-std::log10(step) - 1.0e-9)));
    return {.first = std::ceil(shown.low / step - 1.0e-9) * step, .step = step, .decimals = places};
}

int Chart::getTickCount(const Ticks& ticks, const Range& shown) noexcept {
    const double count = std::floor((shown.high - ticks.first) / ticks.step + 1.0e-6) + 1.0;
    return static_cast<int>(std::clamp(count, 0.0, static_cast<double>(kMaxTicks)));
}

double Chart::getContentWidth(const math::Rect2D& plot) const noexcept {
    return static_cast<double>(plot.width) * zoom;
}

// Values run from the side the UI starts on, and the plot moves back by the offset of the pan.
float Chart::toX(Context& context, const math::Rect2D& plot, double value) const {
    const double along = (value - domain.low) / (domain.high - domain.low) * getContentWidth(plot) - pan.getOffset();
    return context.isRightToLeft() ? plot.getRight() - static_cast<float>(along) : plot.x + static_cast<float>(along);
}

double Chart::toValue(Context& context, const math::Rect2D& plot, float x) const {
    const double content = std::max(1.0, getContentWidth(plot));
    return (static_cast<double>(toAlong(context, plot, x)) + pan.getOffset()) / content * (domain.high - domain.low) + domain.low;
}

// Values past an end of the range stop at it.
float Chart::toY(const math::Rect2D& plot, double value) const noexcept {
    const double share = (std::clamp(value, range.low, range.high) - range.low) / (range.high - range.low);
    return plot.getBottom() - static_cast<float>(share) * plot.height;
}

float Chart::toAlong(Context& context, const math::Rect2D& plot, float x) {
    return context.isRightToLeft() ? plot.getRight() - x : x - plot.x;
}

Chart::Range Chart::getShownDomain(Context& context, const math::Rect2D& plot) const {
    const double start = toValue(context, plot, plot.x);
    const double end = toValue(context, plot, plot.getRight());
    return {.low = std::min(start, end), .high = std::max(start, end)};
}

// Returns the first and the last slot in view with one more past each end, so a line reaches the edges of the plot, for a chart that has slots.
std::pair<std::size_t, std::size_t> Chart::getShownSlots(Context& context, const math::Rect2D& plot) const {
    const Range shown = getShownDomain(context, plot);
    const double origin = getSlotCenter(0);
    const double width = getSlotWidth();
    const auto last = static_cast<double>(getSlotCount() - 1);
    const double first = std::clamp(std::floor((shown.low - origin) / width) - 1.0, 0.0, last);
    const double end = std::clamp(std::ceil((shown.high - origin) / width) + 1.0, 0.0, last);
    return {static_cast<std::size_t>(first), static_cast<std::size_t>(end)};
}

// The slot or bin under a place of the plot, or the nearest point within reach of a finger.
std::optional<std::size_t> Chart::findInspected(Context& context, const math::Rect2D& plot, math::Vec2 point) const {
    if (point.x < plot.x || point.x > plot.getRight()) {
        return std::nullopt;
    }

    if (isPointsOnly()) {
        std::optional<std::size_t> nearest;
        float best = kPickRadius * kPickRadius;
        std::size_t counted = 0;
        for (const Series& entry : series) {
            for (const math::Vec2& at : entry.points) {
                const float dx = toX(context, plot, at.x) - point.x;
                const float dy = toY(plot, at.y) - point.y;
                const float distance = dx * dx + dy * dy;
                if (distance <= best) {
                    best = distance;
                    nearest = counted;
                }

                ++counted;
            }
        }

        return nearest;
    }

    const std::size_t count = getSlotCount();
    if (count == 0) {
        return std::nullopt;
    }

    const double slot = std::round((toValue(context, plot, point.x) - getSlotCenter(0)) / getSlotWidth());
    return static_cast<std::size_t>(std::clamp(slot, 0.0, static_cast<double>(count - 1)));
}

// A press on the plot pans it under a finger while it is longer than the chart, and is a tap otherwise.
GestureInterest Chart::getGestureInterest(const PointerEvent& down) const {
    if (!drawnPlot.contains(down.position)) {
        return {.tap = true};
    }

    return {.tap = true, .scrollsHorizontally = pan.getMaximum() > 0.0, .gliding = pan.isGliding()};
}

void Chart::render(Context& context, const math::Rect2D& bounds) {
    const Areas areas = getAreas(context, bounds);
    drawnPlot = areas.plot;
    drawnRightToLeft = context.isRightToLeft();

    const Widgets::Interaction state = Widgets::interact(context, bounds, 0.0F, "##chart");
    followZoom(context, areas.plot);
    followPan(context, areas.plot);
    followPointer(context, areas.plot);
    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        followKeys(context, areas.plot, *direction);
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    const auto offset = static_cast<float>(pan.getOffset());
    if (offset != paintedOffset || zoom != paintedZoom) {
        paintedOffset = offset;
        paintedZoom = zoom;
        invalidatePaint();
    }
}

// The vertical wheel and the trackpad zoom in as they scroll up and out as they scroll down, around the place under the pointer and gliding between the steps of a wheel, while a zoom that the app sets shows at once.
void Chart::followZoom(Context& context, const math::Rect2D& plot) {
    const double length = std::log2(kMaxZoom) * kZoomDoubling;
    zoomWheel.setRange(length, length);
    if (zoom != wheelZoom && zoomWheel.isResting()) {
        zoomWheel.jumpTo(std::log2(zoom) * kZoomDoubling);
        wheelZoom = zoom;
        zoomAnchor.reset();
    }

    const ItemStack::Id zoomId = context.getId("##zoom");
    const bool underPointer = getPointerState().isOver();
    const double before = zoomWheel.getOffset();
    const Context::WheelScroll wheel = context.takeWheel(zoomId, plot, false, length - before, length, underPointer);
    zoomWheel.follow(wheel, 1.0);
    zoomWheel.update(context.getDeltaSeconds());
    if (zoomWheel.isMoving()) {
        context.requestFrame();
    }

    if (zoomWheel.getOffset() == before) {
        return;
    }

    const std::optional<math::Vec2> position = context.getBackend().getPointer().getPosition();
    if (wheel.motion != Context::WheelScroll::Motion::None && position) {
        zoomAnchor = std::clamp(toAlong(context, plot, position->x), 0.0F, plot.width);
    }

    wheelZoom = std::clamp(std::exp2(zoomWheel.getOffset() / kZoomDoubling), 1.0, kMaxZoom);
    if (wheelZoom != zoom) {
        zoom = wheelZoom;
        context.emit(*this, Zoomed{.zoom = zoom});
    }
}

// The plot keeps the value at the anchor of the zoom in place as the zoom changes, and moves along its length on the pixels of a trackpad and the lines of a wheel, and with a finger past the slop.
void Chart::followPan(Context& context, const math::Rect2D& plot) {
    double offset = pan.getOffset();
    const bool zoomed = zoom != shownZoom;
    if (zoomed) {
        const double anchor = zoomAnchor.value_or(plot.width * 0.5F);
        offset = (offset + anchor) * zoom / shownZoom - anchor;
        shownZoom = zoom;
    }

    pan.setRange(std::max(0.0, getContentWidth(plot) - static_cast<double>(plot.width)), plot.width);
    if (zoomed) {
        pan.jumpTo(offset);
    }

    pan.follow(context, context.getId("##pan"), plot, ScrollPhysics::Clamp);
}

// The mouse shows the values under it, a finger shows them while it holds the plot without moving it, and a tap keeps the values it lands on shown once the pointer leaves, until a tap on the same place lets them go.
void Chart::followPointer(Context& context, const math::Rect2D& plot) {
    const PointerState& state = getPointerState();
    const std::optional<PointerState::Press>& press = state.getPress();
    std::optional<std::size_t> shown = pinned ? inspected : std::nullopt;
    if (press && press->tapped) {
        const std::optional<std::size_t> tapped = findInspected(context, plot, press->position);
        pinned = tapped && !(pinned && tapped == inspected);
        shown = pinned ? tapped : std::nullopt;
    } else if (press && press->isHeld() && !pan.isDragging()) {
        if (const std::optional<std::size_t> held = findInspected(context, plot, press->position)) {
            shown = held;
        }
    } else if (state.isHovered()) {
        const std::optional<math::Vec2> position = context.getBackend().getPointer().getPosition();
        const std::optional<std::size_t> pointed = position ? findInspected(context, plot, *position) : std::nullopt;
        if (pointed) {
            shown = pointed;
        }
    }

    inspect(shown);
}

// Left and right belong to the chart while it has a value to show that way, so a press past the first or the last one moves the focus on.
bool Chart::usesFocusDirection(FocusDirection direction) const noexcept {
    const std::size_t count = getStepCount();
    if (count == 0 || (direction != FocusDirection::Left && direction != FocusDirection::Right)) {
        return false;
    }

    const bool forward = (direction == FocusDirection::Right) != drawnRightToLeft;
    return !inspected || (forward ? *inspected + 1 < count : *inspected > 0);
}

std::size_t Chart::getStepCount() const noexcept {
    return isPointsOnly() ? getPointCount() : getSlotCount();
}

// Left and right show the values of the slot, bin or point before or after the one shown, which stays shown, and the plot moves to keep it in view.
void Chart::followKeys(Context& context, const math::Rect2D& plot, FocusDirection direction) {
    const bool pointsOnly = isPointsOnly();
    const std::size_t count = getStepCount();
    if (count == 0) {
        return;
    }

    const bool forward = Widgets::getStep(context, direction) > 0;
    std::size_t next = forward ? 0 : count - 1;
    if (inspected) {
        next = forward ? std::min(*inspected + 1, count - 1) : (*inspected == 0 ? 0 : *inspected - 1);
    }

    if (inspected != next) {
        context.playSound(Theme::Sound::Step);
    }

    pinned = true;
    inspect(next);
    if (pointsOnly) {
        const auto [owner, index] = locatePoint(next);
        reveal(context, plot, series[owner].points[index].x);
    } else {
        reveal(context, plot, getSlotCenter(next));
    }
}

void Chart::inspect(std::optional<std::size_t> value) {
    if (value != inspected) {
        inspected = value;
        invalidatePaint();
    }
}

// The plot moves the least that shows the value.
void Chart::reveal(Context& context, const math::Rect2D& plot, double value) {
    const double from = (value - domain.low) / (domain.high - domain.low) * getContentWidth(plot);
    pan.reveal(context, from, 0.0, plot.width);
}

// A value shows at most `decimals` decimals, without the zeros that end them.
void Chart::appendValue(std::string& out, double value) const {
    Typography::appendNumber(out, value, decimals);
    if (decimals == 0) {
        return;
    }

    while (out.back() == '0') {
        out.pop_back();
    }

    if (out.back() == '.') {
        out.pop_back();
    }
}

void Chart::appendTick(std::string& out, double value, int places) {
    Typography::appendNumber(out, value, places);
}

// A slot shows its label, or its number counted from one, and a bin the values at its ends.
void Chart::appendSlotLabel(Context& context, std::string& out, std::size_t slot) const {
    if (hasType(SeriesType::Histogram)) {
        const double low = domain.low + getSlotWidth() * static_cast<double>(slot);
        appendValue(out, low);
        out.append(" \u2013 ");
        appendValue(out, low + getSlotWidth());
        return;
    }

    if (slot < labels.size() && !labels[slot].isEmpty()) {
        out.append(context.getText(labels[slot]));
        return;
    }

    Typography::appendNumber(out, static_cast<double>(slot + 1), 0);
}

// The box of the values names the slot on its first line and gives the value of each series on the next ones, or names the series of a point and gives its coordinates.
void Chart::writeTipLine(Context& context, std::string& out, std::size_t line) const {
    if (isPointsOnly()) {
        const auto [owner, index] = locatePoint(*inspected);
        const math::Vec2 point = series[owner].points[index];
        if (line == 0) {
            out.append(getName(context, series[owner]));
            return;
        }

        appendValue(out, point.x);
        out.append(", ");
        appendValue(out, point.y);
        return;
    }

    if (line == 0) {
        appendSlotLabel(context, out, *inspected);
        return;
    }

    const std::size_t owner = getTipSeries(line).value_or(0);
    out.append(getName(context, series[owner]));
    out.append(": ");
    appendValue(out, getSlotValue(series[owner], *inspected).value_or(0.0F));
}

std::size_t Chart::getTipLineCount() const noexcept {
    if (isPointsOnly()) {
        return 2;
    }

    std::size_t count = 1;
    for (const Series& entry : series) {
        if (getSlotValue(entry, *inspected)) {
            ++count;
        }
    }

    return count;
}

// Returns the series whose swatch a line of the box of the values shows: the series of a point beside its name, and each series with a value in the slot beside its value.
std::optional<std::size_t> Chart::getTipSeries(std::size_t line) const noexcept {
    if (isPointsOnly()) {
        return line == 0 ? std::optional<std::size_t>(locatePoint(*inspected).first) : std::nullopt;
    }

    std::size_t counted = 0;
    for (std::size_t index = 0; index < series.size(); ++index) {
        if (getSlotValue(series[index], *inspected) && ++counted == line) {
            return index;
        }
    }

    return std::nullopt;
}

// The axes and the legend draw around the plot, what moves with the pan draws inside the frame, faded along the edges past which the plot continues, in the order areas, bars, lines and points, and the values that the person inspects draw over everything.
void Chart::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const Areas areas = getAreas(context, bounds);
    Surfaces::drawBox(painter, context, areas.frame, getPartStyle("plot"));
    if (legend) {
        paintLegend(painter, context, areas.legend);
    }

    const math::Rect2D& plot = areas.plot;
    const bool empty = isPointsOnly() ? getPointCount() == 0 : getSlotCount() == 0;
    if (plot.width <= 0.0F || plot.height <= 0.0F || empty) {
        return;
    }

    if (axes) {
        paintValueAxis(painter, context, areas);
    }

    const math::Rect2D moving{areas.frame.x, areas.frame.y, areas.frame.width, (axes ? areas.labels.getBottom() : areas.frame.getBottom()) - areas.frame.y};
    const std::optional<graphics2d::Renderer2D::Fade> fade = pan.getFade(context, moving);
    painter.pushClip(moving);
    if (fade) {
        painter.pushFade(moving, *fade);
    }

    if (axes) {
        paintSlotAxis(painter, context, areas);
    }

    paintAreas(painter, context, plot);
    paintBars(painter, context, plot);
    paintLines(painter, context, plot);
    paintPoints(painter, context, plot);
    paintGuide(painter, context, plot);
    if (fade) {
        painter.popFade();
    }

    painter.popClip();
    paintTip(painter, context, bounds, plot);
}

// Each series shows a swatch of its color and its name, one after another from the side the UI starts, as many as the line holds.
void Chart::paintLegend(Painter& painter, Context& context, const math::Rect2D& area) {
    const float swatch = area.height * 0.6F;
    const float radius = swatch * 0.25F;
    const float gap = context.getLength(Theme::Length::SpaceSmall);
    const math::Color color = context.getColor(Theme::Color::Text);
    float along = 0.0F;
    for (std::size_t index = 0; index < series.size(); ++index) {
        const float room = area.width - along - swatch - gap;
        if (room <= 0.0F) {
            return;
        }

        const math::Rect2D mark{area.x + along, area.y + (area.height - swatch) * 0.5F, swatch, swatch};
        painter.drawShape({.bounds = context.mirror(mark, area), .radii = {radius, radius, radius, radius}, .color = getColor(context, index)});

        const std::string_view name = getName(context, series[index]);
        const float width = std::min(room, Typography::measure(context, Theme::Font::Caption, name).x);
        const math::Rect2D label{mark.getRight() + gap, area.y, width, area.height};
        Typography::drawAligned(painter, context, Theme::Font::Caption, context.mirror(label, area), color, name, Alignment::Start);
        along = label.getRight() - area.x + gap * 3.0F;
    }
}

// The values take marks on whole steps up the plot, each with a line across the plot and its label beside it.
void Chart::paintValueAxis(Painter& painter, Context& context, const Areas& areas) {
    const math::Rect2D& plot = areas.plot;
    const Ticks ticks = getTicks(range, plot.height, kValueSpacing);
    const float line = Typography::getLineHeight(context, Theme::Font::Caption);
    const float density = context.getBackend().getDensity().y;
    const float border = roundLength(context.getMetric(Theme::Metric::BorderWidth), density);
    const math::Color grid = context.getColor(Theme::Color::Border);
    const math::Color label = context.getColor(Theme::Color::TextMuted);
    for (int index = 0; index < getTickCount(ticks, range); ++index) {
        const double at = ticks.first + ticks.step * index;
        const float y = toY(plot, at);
        painter.drawShape({.bounds = {plot.x, LayoutContext::roundTo(y, density), plot.width, border}, .color = grid});

        std::string& shown = context.getFrameText();
        appendTick(shown, at, ticks.decimals);
        Typography::drawAligned(painter, context, Theme::Font::Caption, {areas.values.x, y - line * 0.5F, areas.values.width, line}, label, shown, Alignment::End);
    }
}

// The labels of the slots, or the numbers along the plot for points and histograms, lie under their places as far apart as their room needs, and only those in view draw.
void Chart::paintSlotAxis(Painter& painter, Context& context, const Areas& areas) {
    const math::Rect2D& plot = areas.plot;
    const math::Rect2D& strip = areas.labels;
    const math::Color color = context.getColor(Theme::Color::TextMuted);
    const double perUnit = getContentWidth(plot) / (domain.high - domain.low);
    if (isPointsOnly() || hasType(SeriesType::Histogram)) {
        const Range shown = getShownDomain(context, plot);
        const Ticks ticks = getTicks(shown, plot.width, kSlotSpacing);
        const auto room = static_cast<float>(ticks.step * perUnit);
        for (int index = 0; index < getTickCount(ticks, shown); ++index) {
            const double at = ticks.first + ticks.step * index;
            const float x = toX(context, plot, at);
            std::string& written = context.getFrameText();
            appendTick(written, at, ticks.decimals);
            Typography::drawAligned(painter, context, Theme::Font::Caption, {x - room * 0.5F, strip.y, room, strip.height}, color, written, Alignment::Center);
        }

        return;
    }

    const auto [from, to] = getShownSlots(context, plot);
    const double step = getTicks({.low = 0.0, .high = 1.0}, static_cast<float>(perUnit), kSlotSpacing).step;
    const auto every = static_cast<std::size_t>(std::max(1.0, step));
    const auto room = static_cast<float>(static_cast<double>(every) * perUnit);
    for (std::size_t slot = (from + every - 1) / every * every; slot <= to; slot += every) {
        const float x = toX(context, plot, getSlotCenter(slot));
        std::string& written = context.getFrameText();
        appendSlotLabel(context, written, slot);
        Typography::drawAligned(painter, context, Theme::Font::Caption, {x - room * 0.5F, strip.y, room, strip.height}, color, written, Alignment::Center);
    }
}

// The points of a line run through the middle of its slots, and only those in view and one past each end of the view join it, so a zoomed plot paints only what shows.
void Chart::collectLine(Context& context, const math::Rect2D& plot, const Series& entry) {
    points.clear();
    if (entry.values.empty()) {
        return;
    }

    const auto [from, to] = getShownSlots(context, plot);
    const std::size_t last = std::min(to, entry.values.size() - 1);
    for (std::size_t slot = from; slot <= last; ++slot) {
        points.push_back({toX(context, plot, getSlotCenter(slot)), toY(plot, entry.values[slot])});
    }
}

// An area fills the room between its line and the line of zero in a light share of its color. A line that crosses zero closes one outline there and starts the next, since an outline that crosses itself has no inside.
void Chart::paintAreas(Painter& painter, Context& context, const math::Rect2D& plot) {
    const float zeroLine = toY(plot, std::clamp(0.0, range.low, range.high));
    for (std::size_t index = 0; index < series.size(); ++index) {
        const Series& entry = series[index];
        if (entry.type != SeriesType::Area) {
            continue;
        }

        collectLine(context, plot, entry);
        if (points.size() < 2) {
            continue;
        }

        const math::Color color = getColor(context, index);
        const math::Color fill = color.withAlpha(color.a * kAreaAlpha);
        outline.assign({{points.front().x, zeroLine}, points.front()});
        for (std::size_t at = 1; at < points.size(); ++at) {
            const math::Vec2 from = points[at - 1];
            const math::Vec2 to = points[at];
            if ((from.y - zeroLine) * (to.y - zeroLine) < 0.0F) {
                const math::Vec2 crossing{from.x + (to.x - from.x) * (zeroLine - from.y) / (to.y - from.y), zeroLine};
                outline.push_back(crossing);
                painter.drawPolygon(outline, fill);
                outline.assign({crossing});
            }

            outline.push_back(to);
        }

        outline.push_back({points.back().x, zeroLine});
        painter.drawPolygon(outline, fill);
    }
}

// The bars of one slot stand side by side across a share of its width, from the baseline to their values, with the corners away from the baseline rounded, and the bins of histograms fill nearly their whole width. Their edges lie on whole pixels of the screen, so every bar is as wide and as sharp as the next one.
void Chart::paintBars(Painter& painter, Context& context, const math::Rect2D& plot) {
    const bool histogram = hasType(SeriesType::Histogram);
    const SeriesType drawn = histogram ? SeriesType::Histogram : SeriesType::Bar;
    const auto bars = static_cast<float>(std::ranges::count(series, drawn, &Series::type));
    if (bars == 0.0F) {
        return;
    }

    const auto slot = static_cast<float>(getContentWidth(plot) / (domain.high - domain.low) * getSlotWidth());
    const float group = slot * (histogram ? kBinShare : kBarShare);
    const math::Vec2 density = context.getBackend().getDensity();
    const float width = roundLength(group / bars, density.x);
    const float radius = std::min(kBarRadius, width * 0.5F);
    const float zeroLine = LayoutContext::roundTo(toY(plot, std::clamp(0.0, range.low, range.high)), density.y);
    const bool mirrored = context.isRightToLeft();
    const auto [from, to] = getShownSlots(context, plot);
    float placed = 0.0F;
    for (std::size_t index = 0; index < series.size(); ++index) {
        const Series& entry = series[index];
        if (entry.type != drawn) {
            continue;
        }

        const math::Color color = getColor(context, index);
        const float along = width * (mirrored ? bars - placed - 1.0F : placed);
        for (std::size_t at = from; at <= to; ++at) {
            const std::optional<float> value = getSlotValue(entry, at);
            if (!value) {
                break;
            }

            const bool rising = *value > 0.0F;
            const float height = std::fabs(LayoutContext::roundTo(toY(plot, *value), density.y) - zeroLine);
            const float start = LayoutContext::roundTo(toX(context, plot, getSlotCenter(at)) - width * bars * 0.5F, density.x);
            const math::Rect2D laid{start + along, rising ? zeroLine - height : zeroLine, width, height};
            if (laid.height > 0.0F) {
                const float upper = rising ? radius : 0.0F;
                const float lower = rising ? 0.0F : radius;
                painter.drawShape({.bounds = laid, .radii = {upper, upper, lower, lower}, .color = color});
            }
        }

        placed += 1.0F;
    }
}

// A length of less than a pixel, such as the bars of thousands of values, stays as it is, since whole pixels would lay it over its neighbors.
float Chart::roundLength(float length, float density) noexcept {
    return length * density < 1.0F ? length : LayoutContext::roundTo(length, density);
}

// Lines and the edges of areas draw as one stroke each, through the middle of their slots when the chart has bars and from one edge of the plot to the other otherwise.
void Chart::paintLines(Painter& painter, Context& context, const math::Rect2D& plot) {
    for (std::size_t index = 0; index < series.size(); ++index) {
        const Series& entry = series[index];
        if (entry.type != SeriesType::Line && entry.type != SeriesType::Area) {
            continue;
        }

        collectLine(context, plot, entry);
        painter.drawPolyline(points, {.width = lineWidth, .color = getColor(context, index)});
    }
}

// A point is a dot of its color a little wider than the lines, and only the points in view draw.
void Chart::paintPoints(Painter& painter, Context& context, const math::Rect2D& plot) {
    const float radius = lineWidth * kPointScale;
    for (std::size_t index = 0; index < series.size(); ++index) {
        const Series& entry = series[index];
        if (entry.type != SeriesType::Scatter) {
            continue;
        }

        const math::Color color = getColor(context, index);
        for (const math::Vec2& point : entry.points) {
            const float x = toX(context, plot, point.x);
            if (x < plot.x - radius || x > plot.getRight() + radius) {
                continue;
            }

            const float y = toY(plot, point.y);
            painter.drawShape({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = {x - radius, y - radius, radius * 2.0F, radius * 2.0F}, .color = color});
        }
    }
}

// The slot or bin that the person inspects shows a line across the plot with a dot on each line and area at its value, and the point that the person inspects a ring around it.
void Chart::paintGuide(Painter& painter, Context& context, const math::Rect2D& plot) {
    if (!inspected) {
        return;
    }

    const float radius = lineWidth * kPointScale;
    if (isPointsOnly()) {
        const auto [owner, index] = locatePoint(*inspected);
        const math::Vec2 point = series[owner].points[index];
        const float focus = context.getMetric(Theme::Metric::FocusWidth);
        const float ring = radius + focus * 2.0F;
        const math::Vec2 center{toX(context, plot, point.x), toY(plot, point.y)};
        painter.drawOutline({center.x - ring, center.y - ring, ring * 2.0F, ring * 2.0F}, ring, focus, context.getColor(Theme::Color::Focus));
        return;
    }

    const float x = toX(context, plot, getSlotCenter(*inspected));
    Widgets::line(painter, {x, plot.y}, {x, plot.getBottom()}, context.getMetric(Theme::Metric::BorderWidth), context.getColor(Theme::Color::BorderStrong));
    for (std::size_t index = 0; index < series.size(); ++index) {
        const Series& entry = series[index];
        const std::optional<float> value = getSlotValue(entry, *inspected);
        if ((entry.type != SeriesType::Line && entry.type != SeriesType::Area) || !value) {
            continue;
        }

        const float y = toY(plot, *value);
        painter.drawShape({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = {x - radius, y - radius, radius * 2.0F, radius * 2.0F}, .color = getColor(context, index)});
    }
}

// The values of what the person inspects show in the part `tooltip` beside the guide, on the side with room for it, each line of a series beside a swatch of its color.
void Chart::paintTip(Painter& painter, Context& context, const math::Rect2D& bounds, const math::Rect2D& plot) {
    if (!inspected) {
        return;
    }

    math::Vec2 anchor{toX(context, plot, getSlotCenter(*inspected)), plot.y};
    if (isPointsOnly()) {
        const auto [owner, index] = locatePoint(*inspected);
        const math::Vec2 point = series[owner].points[index];
        anchor = {toX(context, plot, point.x), toY(plot, point.y)};
    }

    if (anchor.x < plot.x || anchor.x > plot.getRight()) {
        return;
    }

    const ResolvedStyle::Part& part = getPartStyle("tooltip");
    const math::Insets padding = part.padding.value_or(math::Insets{});
    const float line = Typography::getLineHeight(context, Theme::Font::Caption);
    const float swatch = line * 0.6F;
    const float radius = swatch * 0.25F;
    const float gap = context.getLength(Theme::Length::SpaceSmall);
    const std::size_t lines = getTipLineCount();
    float widest = 0.0F;
    for (std::size_t index = 0; index < lines; ++index) {
        std::string& shown = context.getFrameText();
        writeTipLine(context, shown, index);
        const float mark = getTipSeries(index) ? swatch + gap : 0.0F;
        widest = std::max(widest, mark + Typography::measure(context, Theme::Font::Caption, shown).x);
    }

    // The box stands after the guide, or before it where the chart ends first, and stays inside the chart.
    const math::Vec2 size{widest + padding.left + padding.right, line * static_cast<float>(lines) + padding.top + padding.bottom};
    const float after = anchor.x + gap;
    const float x = after + size.x > bounds.getRight() ? anchor.x - gap - size.x : after;
    const math::Rect2D box{std::clamp(x, bounds.x, std::max(bounds.x, bounds.getRight() - size.x)), std::clamp(anchor.y, bounds.y, std::max(bounds.y, bounds.getBottom() - size.y)), size.x, size.y};
    Surfaces::drawBox(painter, context, box, part);

    const math::Color color = part.textColor.value_or(context.getColor(Theme::Color::OnTooltip));
    for (std::size_t index = 0; index < lines; ++index) {
        const math::Rect2D row{box.x + padding.left, box.y + padding.top + line * static_cast<float>(index), widest, line};
        float start = 0.0F;
        if (const std::optional<std::size_t> owner = getTipSeries(index)) {
            const math::Rect2D mark{row.x, row.y + (line - swatch) * 0.5F, swatch, swatch};
            painter.drawShape({.bounds = context.mirror(mark, row), .radii = {radius, radius, radius, radius}, .color = getColor(context, *owner)});
            start = swatch + gap;
        }

        std::string& shown = context.getFrameText();
        writeTipLine(context, shown, index);
        Typography::drawAligned(painter, context, Theme::Font::Caption, context.mirror({row.x + start, row.y, row.width - start, line}, row), color, shown, Alignment::Start);
    }
}

// The values that the person inspects read as the value of the chart, one line of the box of the values after another.
bool Chart::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Image;
    element.label.assign(context.getText(text));
    if (!inspected) {
        return true;
    }

    for (std::size_t line = 0; line < getTipLineCount(); ++line) {
        if (line > 0) {
            element.value.append(", ");
        }

        writeTipLine(context, element.value, line);
    }

    return true;
}

// The plot is a panel of the theme with the padding that keeps the lines and bars off its edges, and the values that the person inspects show in a box of the tooltip color.
void Chart::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Component::writeDefaultStyle(context, style);
    BoxStyle& plot = style.getPart("plot").getBase().box;
    plot.background = std::vector<Paint>{Paint(Theme::Color::Raised)};
    plot.radius = Corners::all(context.getMetric(Theme::Metric::CellRadius));
    plot.padding = Edges::all(context.getMetric(Theme::Metric::RowPadding) * 0.5F);

    BoxStyle& tip = style.getPart("tooltip").getBase().box;
    tip.background = std::vector<Paint>{Paint(Theme::Color::Tooltip)};
    tip.radius = Corners::all(context.getMetric(Theme::Metric::CellRadius));
    tip.padding = Edges::all(context.getLength(Theme::Length::SpaceSmall));
}

} // namespace haylen::ui
