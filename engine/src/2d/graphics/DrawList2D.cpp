#include "haylen/2d/graphics/DrawList2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "haylen/text/RichText.hpp"

namespace haylen::graphics2d {

const Path2D& DrawList2D::KeptPath::follow(std::span<const math::Vec2> value, bool isClosed) const {
    if (path && closed == isClosed && std::ranges::equal(points, value)) {
        return *path;
    }

    if (!path) {
        path.emplace();
    }

    points.assign(value.begin(), value.end());
    closed = isClosed;
    path->clear();
    const bool finite = std::ranges::all_of(points, [](math::Vec2 point) { return std::isfinite(point.x) && std::isfinite(point.y); });
    if (points.size() < 2 || !finite) {
        return *path;
    }

    path->moveTo(points.front());
    for (const math::Vec2 point : std::span(points).subspan(1)) {
        path->lineTo(point);
    }

    if (closed) {
        path->close();
    }

    return *path;
}

math::Rect2D DrawList2D::getBounds() const {
    math::Rect2D bounds;
    bool found = false;
    for (const Command& command : getCommands()) {
        const std::optional<math::Rect2D> painted = getPainted(command);
        if (!painted || painted->isEmpty()) {
            continue;
        }

        bounds = found ? bounds.merged(*painted) : *painted;
        found = true;
    }

    return bounds;
}

bool DrawList2D::releaseTextures() noexcept {
    bool drawn = false;
    for (std::size_t index = 0; index < commands.size(); ++index) {
        graphics::Texture* texture = findTexture(commands[index]);
        if (texture == nullptr || !texture->isValid()) {
            continue;
        }

        *texture = {};
        if (graphics::Texture* normalMap = findNormalMap(commands[index])) {
            *normalMap = {};
        }

        drawn = drawn || index < used;
    }

    if (drawn) {
        clear();
    }

    return drawn;
}

graphics::Texture* DrawList2D::findNormalMap(Command& command) noexcept {
    if (auto* image = std::get_if<Image>(&command)) {
        return &image->normalMap;
    }

    auto* mesh = std::get_if<Mesh>(&command);
    return mesh != nullptr ? &mesh->normalMap : nullptr;
}

graphics::Texture* DrawList2D::findTexture(Command& command) noexcept {
    if (auto* shape = std::get_if<Shape>(&command)) {
        return &shape->shape.texture;
    }

    if (auto* glass = std::get_if<Glass>(&command)) {
        return &glass->shape.texture;
    }

    if (auto* fill = std::get_if<PathFill>(&command)) {
        return &fill->fill.texture;
    }

    if (auto* line = std::get_if<PathStroke>(&command)) {
        return &line->stroke.texture;
    }

    if (auto* slice = std::get_if<NineSlice>(&command)) {
        return &slice->slice.texture;
    }

    if (auto* image = std::get_if<Image>(&command)) {
        return &image->texture;
    }

    if (auto* mesh = std::get_if<Mesh>(&command)) {
        return &mesh->texture;
    }

    return nullptr;
}

std::optional<math::Rect2D> DrawList2D::getPainted(const Command& command) {
    if (const auto* shape = std::get_if<Shape>(&command)) {
        return shape->shape.bounds;
    }
    if (const auto* glass = std::get_if<Glass>(&command)) {
        return glass->shape.bounds;
    }
    if (const auto* box = std::get_if<Box>(&command)) {
        return getPainted(*box);
    }
    if (const auto* polygon = std::get_if<Polygon>(&command)) {
        return getPainted(polygon->points, 0.0F);
    }
    if (const auto* line = std::get_if<Polyline>(&command)) {
        return getPainted(line->points, line->width * 0.5F);
    }
    if (const auto* fill = std::get_if<PathFill>(&command)) {
        return getPainted(*fill->path, fill->transform, 0.0F);
    }
    if (const auto* line = std::get_if<PathStroke>(&command)) {
        return getPainted(*line->path, line->transform, line->stroke.width * 0.5F);
    }
    if (const auto* text = std::get_if<Text>(&command)) {
        return text->layout ? std::optional(math::Rect2D(text->position.x, text->position.y, text->layout->size.x, text->layout->size.y)) : std::nullopt;
    }
    if (const auto* rich = std::get_if<RichText>(&command)) {
        const math::Vec2 size = rich->richText ? rich->richText->getSize() * rich->scale : math::Vec2{};
        return math::Rect2D(rich->position.x, rich->position.y, size.x, size.y);
    }
    if (const auto* slice = std::get_if<NineSlice>(&command)) {
        return slice->area;
    }
    if (const auto* image = std::get_if<Image>(&command)) {
        return image->area;
    }
    if (const auto* mesh = std::get_if<Mesh>(&command)) {
        return getPainted(*mesh);
    }

    return std::nullopt;
}

math::Rect2D DrawList2D::getPainted(const Box& box) {
    math::Rect2D painted = box.rect;
    for (const graphics2d::Box2D::Shadow& shadow : box.box.shadows) {
        if (!shadow.inset) {
            const math::Rect2D cast = box.rect.expanded(shadow.blur + shadow.spread);
            painted = painted.merged({cast.x + shadow.offset.x, cast.y + shadow.offset.y, cast.width, cast.height});
        }
    }

    if (box.box.outline.width > 0.0F) {
        painted = painted.merged(box.rect.expanded(box.box.outline.offset + box.box.outline.width));
    }

    return painted;
}

std::optional<math::Rect2D> DrawList2D::getPainted(const Mesh& mesh) {
    if (mesh.vertices.empty()) {
        return std::nullopt;
    }

    math::Vec2 low = mesh.vertices.front().position;
    math::Vec2 high = low;
    for (const MeshVertex2D& vertex : mesh.vertices) {
        low = math::Vec2::min(low, vertex.position);
        high = math::Vec2::max(high, vertex.position);
    }

    return math::Rect2D::fromMinMax(low, high);
}

std::optional<math::Rect2D> DrawList2D::getPainted(std::span<const math::Vec2> points, float reach) {
    if (points.empty()) {
        return std::nullopt;
    }

    math::Vec2 low = points.front();
    math::Vec2 high = points.front();
    for (const math::Vec2 point : points) {
        low = math::Vec2::min(low, point);
        high = math::Vec2::max(high, point);
    }

    return math::Rect2D::fromMinMax(low, high).expanded(reach);
}

std::optional<math::Rect2D> DrawList2D::getPainted(const Path2D& path, const math::Transform2D& transform, float reach) {
    const math::Rect2D bounds = path.getBounds();
    if (bounds == math::Rect2D{}) {
        return std::nullopt;
    }

    const math::Rect2D area = bounds.expanded(reach);
    const std::array<math::Vec2, 4> corners{transform.apply(area.getMin()), transform.apply({area.getRight(), area.getTop()}), transform.apply(area.getMax()), transform.apply({area.getLeft(), area.getBottom()})};
    return getPainted(corners, 0.0F);
}

} // namespace haylen::graphics2d
