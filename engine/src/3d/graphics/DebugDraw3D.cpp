#include "haylen/3d/graphics/DebugDraw3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

void DebugDraw3D::begin(math::Vec3 cameraRight, math::Vec3 cameraUp, std::weak_ptr<RenderWorld3D> viewWorld) noexcept {
    lines.clear();
    labels.clear();
    text.clear();
    shownLines = 0;
    shownLabels = 0;
    right = cameraRight;
    up = cameraUp;
    world = std::move(viewWorld);
    depthTest = true;
    full = false;
}

void DebugDraw3D::append(const DebugDraw3D& other) {
    const std::size_t taken = std::min(other.lines.size(), kMaxLines - lines.size());
    lines.insert(lines.end(), other.lines.begin(), other.lines.begin() + static_cast<std::ptrdiff_t>(taken));
    full = full || other.full || taken < other.lines.size();
    for (const Label& label : other.labels) {
        drawText(label.position, other.getText(label), label.color, label.style);
    }
}

void DebugDraw3D::finishFrame() noexcept {
    static_cast<void>(removeEnded(lines.size(), labels.size()));
    full = false;
}

// What code added since the last frame that drew keeps its whole duration, so a line of a short one always shows once.
bool DebugDraw3D::advance(float seconds) noexcept {
    for (Line& line : std::span(lines).first(shownLines)) {
        line.style.duration -= seconds;
    }

    for (Label& label : std::span(labels).first(shownLabels)) {
        label.style.duration -= seconds;
    }

    return removeEnded(shownLines, shownLabels);
}

void DebugDraw3D::shiftOrigin(const math::DVec3& offset) {
    if (!offset.isFinite()) {
        throw std::invalid_argument("The offset of the origin of a debug drawing of 3D must be a vector of three finite numbers.");
    }

    for (Line& line : lines) {
        line.from = offset.rebase(line.from);
        line.to = offset.rebase(line.to);
    }

    for (Label& label : labels) {
        label.position = offset.rebase(label.position);
    }
}

// The labels lie in the order of their texts, so the texts that stay move to the front in place.
bool DebugDraw3D::removeEnded(std::size_t lineCount, std::size_t labelCount) noexcept {
    const auto lastLine = lines.begin() + static_cast<std::ptrdiff_t>(lineCount);
    const auto endedLine = std::remove_if(lines.begin(), lastLine, [](const Line& line) { return !(line.style.duration > 0.0F); });
    shownLines = static_cast<std::size_t>(endedLine - lines.begin());
    lines.erase(endedLine, lastLine);

    const auto lastLabel = labels.begin() + static_cast<std::ptrdiff_t>(labelCount);
    const auto endedLabel = std::remove_if(labels.begin(), lastLabel, [](const Label& label) { return !(label.style.duration > 0.0F); });
    shownLabels = static_cast<std::size_t>(endedLabel - labels.begin());
    labels.erase(endedLabel, lastLabel);

    std::size_t end = 0;
    for (Label& label : labels) {
        if (label.first != end) {
            std::copy_n(text.begin() + static_cast<std::ptrdiff_t>(label.first), label.length, text.begin() + static_cast<std::ptrdiff_t>(end));
            label.first = end;
        }

        end += label.length;
    }

    text.resize(end);
    return shownLines < lineCount || shownLabels < labelCount;
}

// A line with an end that is not a finite number has no place in the view, so it draws nothing.
void DebugDraw3D::drawLine(math::Vec3 from, math::Vec3 to, math::Color color, const Style& style) noexcept {
    if (!from.isFinite() || !to.isFinite() || !std::isfinite(style.thickness) || style.thickness <= 0.0F) {
        return;
    }

    if (lines.size() == kMaxLines) {
        full = true;
        return;
    }

    lines.push_back({.from = from, .to = to, .color = color, .style = style});
}

// A label at a point that is not a finite number, of a size that is not above 0 or without text draws nothing.
void DebugDraw3D::drawText(math::Vec3 position, std::string_view content, math::Color color, const LabelStyle& style) noexcept {
    if (!position.isFinite() || !std::isfinite(style.size) || style.size <= 0.0F || content.empty()) {
        return;
    }

    if (text.size() + content.size() > kMaxLabelBytes) {
        full = true;
        return;
    }

    labels.push_back({.position = position, .color = color, .style = style, .first = text.size(), .length = content.size()});
    text.append(content);
}

void DebugDraw3D::drawBox(const math::Box3D& box, math::Color color, const Style& style) noexcept {
    const math::Vec3 center = (box.min + box.max) * 0.5F;
    drawBox(center, (box.max - box.min) * 0.5F, math::Quat::identity(), color, style);
}

void DebugDraw3D::drawBox(math::Vec3 center, math::Vec3 halfExtents, const math::Quat& rotation, math::Color color, const Style& style) noexcept {
    Corners corners{};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const math::Vec3 corner{(index & 1U) != 0 ? halfExtents.x : -halfExtents.x, (index & 2U) != 0 ? halfExtents.y : -halfExtents.y, (index & 4U) != 0 ? halfExtents.z : -halfExtents.z};
        corners[index] = center + rotation.rotate(corner);
    }

    drawEdges(corners, color, style);
}

void DebugDraw3D::drawBox(const math::Box3D& box, const math::Mat4& transform, math::Color color, const Style& style) noexcept {
    Corners corners{};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const math::Vec4 corner = transform * math::Vec4{(index & 1U) != 0 ? box.max.x : box.min.x, (index & 2U) != 0 ? box.max.y : box.min.y, (index & 4U) != 0 ? box.max.z : box.min.z, 1.0F};
        corners[index] = math::Vec3{corner.x, corner.y, corner.z} * (1.0F / corner.w);
    }

    drawEdges(corners, color, style);
}

void DebugDraw3D::drawEdges(const Corners& corners, math::Color color, const Style& style) noexcept {
    for (std::size_t index = 0; index < corners.size(); ++index) {
        for (std::size_t bit = 1; bit < corners.size(); bit <<= 1U) {
            if ((index & bit) == 0) {
                drawLine(corners[index], corners[index | bit], color, style);
            }
        }
    }
}

void DebugDraw3D::drawSphere(math::Vec3 center, float radius, math::Color color, const Style& style) noexcept {
    drawArcLines(center, math::Vec3::right(), math::Vec3::up(), radius, 0.0F, math::Math::kTau, color, style);
    drawArcLines(center, math::Vec3::up(), math::Vec3{0.0F, 0.0F, 1.0F}, radius, 0.0F, math::Math::kTau, color, style);
    drawArcLines(center, math::Vec3{0.0F, 0.0F, 1.0F}, math::Vec3::right(), radius, 0.0F, math::Math::kTau, color, style);
}

void DebugDraw3D::drawCircle(math::Vec3 center, math::Vec3 normal, float radius, math::Color color, const Style& style) noexcept {
    const auto [first, second] = getAcross(normal);
    drawArcLines(center, first, second, radius, 0.0F, math::Math::kTau, color, style);
}

void DebugDraw3D::drawCapsule(math::Vec3 from, math::Vec3 to, float radius, math::Color color, const Style& style) noexcept {
    drawRound(from, to, radius, true, color, style);
}

void DebugDraw3D::drawCylinder(math::Vec3 from, math::Vec3 to, float radius, math::Color color, const Style& style) noexcept {
    drawRound(from, to, radius, false, color, style);
}

// The caps of a capsule are two half circles across each end, which turn away from the other end.
void DebugDraw3D::drawRound(math::Vec3 from, math::Vec3 to, float radius, bool caps, math::Color color, const Style& style) noexcept {
    const math::Vec3 axis = to - from;
    const auto [first, second] = getAcross(axis);
    drawArcLines(from, first, second, radius, 0.0F, math::Math::kTau, color, style);
    drawArcLines(to, first, second, radius, 0.0F, math::Math::kTau, color, style);
    for (const math::Vec3 side : {first, second, first * -1.0F, second * -1.0F}) {
        drawLine(from + side * radius, to + side * radius, color, style);
    }

    if (!caps) {
        return;
    }

    const float length = axis.getLength();
    const math::Vec3 along = length > 0.0F ? axis / length : math::Vec3::up();
    drawArcLines(to, first, along, radius, 0.0F, math::Math::kPi, color, style);
    drawArcLines(to, second, along, radius, 0.0F, math::Math::kPi, color, style);
    drawArcLines(from, first, along * -1.0F, radius, 0.0F, math::Math::kPi, color, style);
    drawArcLines(from, second, along * -1.0F, radius, 0.0F, math::Math::kPi, color, style);
}

void DebugDraw3D::drawCone(math::Vec3 tip, math::Vec3 direction, float halfAngle, float length, math::Color color, const Style& style) noexcept {
    const float size = direction.getLength();
    if (!(size > 0.0F) || !(length > 0.0F)) {
        return;
    }

    const math::Vec3 middle = tip + direction * (length * math::Math::cos(halfAngle) / size);
    const float radius = length * math::Math::sin(halfAngle);
    const auto [first, second] = getAcross(direction);
    drawArcLines(middle, first, second, radius, 0.0F, math::Math::kTau, color, style);
    for (const math::Vec3 side : {first, second, first * -1.0F, second * -1.0F}) {
        drawLine(tip, middle + side * radius, color, style);
    }
}

void DebugDraw3D::drawArrow(math::Vec3 from, math::Vec3 to, math::Color color, const Style& style) noexcept {
    drawLine(from, to, color, style);
    const math::Vec3 axis = to - from;
    const float length = axis.getLength();
    if (!(length > 0.0F)) {
        return;
    }

    const float head = std::min(length * 0.2F, kArrowHead);
    const math::Vec3 back = to - axis * (head / length);
    const auto [first, second] = getAcross(axis);
    for (const math::Vec3 side : {first, second, first * -1.0F, second * -1.0F}) {
        drawLine(to, back + side * (head * 0.5F), color, style);
    }
}

void DebugDraw3D::drawPolyline(std::span<const math::Vec3> points, bool closed, math::Color color, const Style& style) noexcept {
    for (std::size_t index = 1; index < points.size(); ++index) {
        drawLine(points[index - 1], points[index], color, style);
    }

    if (closed && points.size() > 2) {
        drawLine(points.back(), points.front(), color, style);
    }
}

void DebugDraw3D::drawAxes(const math::Mat4& transform, float length, const Style& style) noexcept {
    const math::Vec3 origin = transform.getTranslation();
    const std::array<math::Color, 3> colors{kAxisX, kAxisY, kAxisZ};
    for (std::size_t axis = 0; axis < colors.size(); ++axis) {
        const math::Vec3 direction = transform.getColumn(axis).getXyz();
        const float scale = direction.getLength();
        if (scale > 0.0F) {
            drawArrow(origin, origin + direction * (length / scale), colors[axis], style);
        }
    }
}

// A grid whose lines the drawing has no room for stops there, whatever its count of cells.
void DebugDraw3D::drawGrid(math::Vec3 center, math::Vec3 normal, float size, int divisions, math::Color color, const Style& style) noexcept {
    if (!(size > 0.0F) || divisions < 1) {
        return;
    }

    const auto [first, second] = getAcross(normal);
    const float half = size * 0.5F;
    for (int step = 0; step <= divisions && !full; ++step) {
        const float offset = size * (static_cast<float>(step) / static_cast<float>(divisions)) - half;
        drawLine(center + first * offset - second * half, center + first * offset + second * half, color, style);
        drawLine(center + second * offset - first * half, center + second * offset + first * half, color, style);
    }
}

void DebugDraw3D::drawPolarGrid(math::Vec3 center, math::Vec3 normal, float radius, int rings, int sectors, math::Color color, const Style& style) noexcept {
    if (!(radius > 0.0F)) {
        return;
    }

    const auto [first, second] = getAcross(normal);
    for (int ring = 1; ring <= rings && !full; ++ring) {
        drawArcLines(center, first, second, radius * (static_cast<float>(ring) / static_cast<float>(rings)), 0.0F, math::Math::kTau, color, style);
    }

    for (int sector = 0; sector < sectors && !full; ++sector) {
        const float angle = math::Math::kTau * (static_cast<float>(sector) / static_cast<float>(sectors));
        drawLine(center, center + (first * math::Math::cos(angle) + second * math::Math::sin(angle)) * radius, color, style);
    }
}

void DebugDraw3D::drawPlane(math::Vec3 center, math::Vec3 normal, float size, math::Color color, const Style& style) noexcept {
    if (!(size > 0.0F)) {
        return;
    }

    const auto [first, second] = getAcross(normal);
    const math::Vec3 wide = first * (size * 0.5F);
    const math::Vec3 tall = second * (size * 0.5F);
    const std::array<math::Vec3, 4> corners{center - wide - tall, center + wide - tall, center + wide + tall, center - wide + tall};
    drawPolyline(corners, true, color, style);
    drawLine(corners[0], corners[2], color, style);
    drawLine(corners[1], corners[3], color, style);
    drawArrow(center, center + math::Vec3::cross(first, second) * (size * 0.25F), color, style);
}

void DebugDraw3D::drawArcLines(math::Vec3 center, math::Vec3 first, math::Vec3 second, float radius, float startAngle, float endAngle, math::Color color, const Style& style) noexcept {
    if (!std::isfinite(radius) || radius <= 0.0F || !std::isfinite(startAngle) || !std::isfinite(endAngle)) {
        return;
    }

    const float sweep = endAngle - startAngle;
    const int count = std::clamp(static_cast<int>(std::ceil(std::fabs(sweep) / math::Math::kTau * static_cast<float>(kCircleLines))), 1, kCircleLines);
    math::Vec3 previous = center + (first * math::Math::cos(startAngle) + second * math::Math::sin(startAngle)) * radius;
    for (int step = 1; step <= count; ++step) {
        const float angle = startAngle + sweep * static_cast<float>(step) / static_cast<float>(count);
        const math::Vec3 next = center + (first * math::Math::cos(angle) + second * math::Math::sin(angle)) * radius;
        drawLine(previous, next, color, style);
        previous = next;
    }
}

std::pair<math::Vec3, math::Vec3> DebugDraw3D::getAcross(math::Vec3 direction) noexcept {
    const float length = direction.getLength();
    const math::Vec3 normal = length > 0.0F && std::isfinite(length) ? direction / length : math::Vec3::up();
    const math::Vec3 helper = std::fabs(normal.y) < 0.9F ? math::Vec3::up() : math::Vec3::right();
    const math::Vec3 first = math::Vec3::cross(helper, normal);
    const math::Vec3 unit = first / first.getLength();
    return {unit, math::Vec3::cross(normal, unit)};
}

debug::DrawingDestination DebugDraw3D::getDestination() noexcept {
    return debug::DrawingDestination::View;
}

// The thicknesses of a view are points of the screen, which hold one unit each.
float DebugDraw3D::getUnitSize() noexcept {
    return 1.0F;
}

void DebugDraw3D::drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) noexcept {
    drawLine(from, to, color, {.thickness = thickness, .depthTest = depthTest});
}

void DebugDraw3D::drawPolyline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept {
    drawPoints(points, false, thickness, color);
}

void DebugDraw3D::drawOutline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept {
    drawPoints(points, true, thickness, color);
}

void DebugDraw3D::drawPoints(std::span<const HaylenVec3> points, bool closed, float thickness, math::Color color) noexcept {
    const Style style{.thickness = thickness, .depthTest = depthTest};
    for (std::size_t index = 1; index < points.size(); ++index) {
        drawLine(core::ContractValues::fromC(points[index - 1]), core::ContractValues::fromC(points[index]), color, style);
    }

    if (closed && points.size() > 2) {
        drawLine(core::ContractValues::fromC(points.back()), core::ContractValues::fromC(points.front()), color, style);
    }
}

// A view of 3D draws no filled shape, so a filled circle draws its edge.
void DebugDraw3D::drawCircle(math::Vec3 center, float radius, math::Color color) noexcept {
    drawArcLines(center, right, up, radius, 0.0F, math::Math::kTau, color, {.depthTest = depthTest});
}

void DebugDraw3D::drawRing(math::Vec3 center, float radius, float thickness, math::Color color) noexcept {
    drawArcLines(center, right, up, radius, 0.0F, math::Math::kTau, color, {.thickness = thickness, .depthTest = depthTest});
}

void DebugDraw3D::drawArc(math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, math::Color color) noexcept {
    drawArcLines(center, right, up, radius, startAngle, endAngle, color, {.thickness = thickness, .depthTest = depthTest});
}

void DebugDraw3D::drawText(math::Vec3 position, std::string_view content, float size, math::Color color) noexcept {
    drawText(position, content, color, {.size = size});
}

void DebugDraw3D::setDepthTest(bool enabled) noexcept {
    depthTest = enabled;
}

} // namespace haylen::graphics3d
