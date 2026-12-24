#include "2d/graphics/PolygonShapes2DService.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::graphics2d {

void PolygonShapes2DService::stop() noexcept {
    shapes.clear();
    engine = nullptr;
}

std::shared_ptr<const PolygonShape2D> PolygonShapes2DService::getShape(HaylenHandle shape) const {
    return shape == 0 ? nullptr : find(shape).shape;
}

HaylenHandle PolygonShapes2DService::create(HaylenOwner owner, const PolygonShapes2DClient::Polygon& options) {
    math::RoundedPolygon2D::Description description = toDescription(options);
    std::shared_ptr<PolygonShape2D> made;
    check([&] { made = std::make_shared<PolygonShape2D>(math::RoundedPolygon2D(std::move(description))); });
    return keep(owner, std::move(made));
}

HaylenHandle PolygonShapes2DService::createMorph(HaylenOwner owner, HaylenHandle start, HaylenHandle finish, const PolygonShapes2DClient::Morph& options) {
    auto made = std::make_shared<PolygonShape2D>(*find(start).shape, *find(finish).shape);
    check([&] { made->setProgress(options.progress); });
    return keep(owner, std::move(made));
}

void PolygonShapes2DService::release(HaylenHandle shape) {
    static_cast<void>(find(shape));
    shapes.erase(shape);
}

void PolygonShapes2DService::setProgress(HaylenHandle shape, float progress) {
    PolygonShape2D& found = *find(shape).shape;
    check([&] { found.setProgress(progress); });
}

bool PolygonShapes2DService::contains(HaylenHandle shape, math::Rect2D area, math::Vec2 point) {
    return find(shape).shape->contains(area, point);
}

const PolygonShapes2DService::Entry& PolygonShapes2DService::find(HaylenHandle shape) const {
    const auto found = shapes.find(shape);
    if (found == shapes.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The polygon shape {} was released or its owner ended.", shape));
    }

    return found->second;
}

// The shapes whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle PolygonShapes2DService::keep(HaylenOwner owner, std::shared_ptr<PolygonShape2D> shape) {
    std::erase_if(shapes, [](const auto& entry) { return entry.second.owner.isEnded(); });
    const HaylenHandle handle = next++;
    shapes.emplace(handle, Entry{.shape = std::move(shape), .owner = engine->getKernel().getLifetimes().toLifetime(owner)});
    return handle;
}

// A kind takes only the values that its polygon has, so a plugin leaves the others as they are.
math::RoundedPolygon2D::Description PolygonShapes2DService::toDescription(const PolygonShapes2DClient::Polygon& polygon) {
    using Kind = math::RoundedPolygon2D::Kind;
    math::RoundedPolygon2D::Description description;
    description.kind = core::ContractEnums::convert<Kind>(polygon.kind, "polygon kind");
    if (description.kind == Kind::Regular || description.kind == Kind::Star) {
        constexpr auto kMost = static_cast<std::uint32_t>(std::numeric_limits<int>::max());
        description.points = static_cast<int>(std::min(polygon.points, kMost));
    }

    if (description.kind == Kind::Star) {
        description.innerRadius = polygon.innerRadius;
    }

    // clang-format off
    const auto toShare = [](float value) -> std::optional<float> {
        return value < 0.0F ? std::nullopt : std::optional<float>(value);
    };
    // clang-format on
    description.rounding = polygon.rounding;
    description.innerRounding = toShare(polygon.innerRounding);
    description.smoothing = polygon.smoothing;
    description.rotation = polygon.rotation;
    if (description.kind == Kind::Custom) {
        description.vertices.reserve(polygon.vertices.size());
        for (const HaylenGraphics2DPolygonShapes2DVertex& item : polygon.vertices) {
            const PolygonShapes2DClient::Vertex vertex = PolygonShapes2DClient::Vertex::fromC(item);
            description.vertices.push_back({.position = vertex.position, .rounding = toShare(vertex.rounding), .smoothing = toShare(vertex.smoothing)});
        }
    }

    return description;
}

void PolygonShapes2DService::check(const std::function<void()>& call) {
    try {
        call();
    } catch (const std::invalid_argument& problem) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, problem.what());
    }
}

} // namespace haylen::graphics2d
