#include "2d/graphics/Paths2DService.hpp"

#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "2d/graphics/PolygonShapes2DService.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

const std::shared_ptr<Path2D>& Paths2DService::getPath(HaylenHandle path) const {
    const std::shared_ptr<Path2D>* found = paths.find(path);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The path {} of 2D was released or its owner ended.", path));
    }

    return *found;
}

HaylenHandle Paths2DService::create(HaylenOwner owner, const Paths2DClient::Commands& options) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    draft(options);
    return paths.add(std::make_shared<Path2D>(drafted), lifetime);
}

void Paths2DService::release(HaylenHandle path) {
    paths.remove(path, std::format("The path {} of 2D", path));
}

// The path takes the commands into its own storage and keeps its triangles, which its next draw compares with the commands they were built from.
void Paths2DService::setCommands(HaylenHandle path, const Paths2DClient::Commands& commands) {
    const std::shared_ptr<Path2D>& found = getPath(path);
    draft(commands);
    *found = drafted;
}

void Paths2DService::trace(HaylenHandle path, HaylenHandle shape, math::Rect2D area) {
    const std::shared_ptr<Path2D>& found = getPath(path);
    const std::shared_ptr<const PolygonShape2D> traced = polygons->getShape(shape);
    if (!traced) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "A path traces a polygon shape, while it was given the handle 0. Make a shape with \"PolygonShapes2D\" first.");
    }

    core::ContractError::asInvalidResult([&] { traced->trace(area, *found); });
}

math::Rect2D Paths2DService::getBounds(HaylenHandle path) {
    return getPath(path)->getBounds();
}

void Paths2DService::readOutlines(HaylenHandle path, float tolerance, HaylenSink outlines) {
    const std::shared_ptr<Path2D>& found = getPath(path);
    Path2D::Outlines lines;
    core::ContractError::asInvalidResult([&] { found->flatten(tolerance, lines); });

    std::vector<HaylenVec2> points;
    points.reserve(lines.points.size());
    for (const math::Vec2 point : lines.points) {
        points.push_back(core::ContractValues::toC(point));
    }

    std::span<const HaylenVec2> rest = points;
    for (std::size_t index = 0; index < lines.counts.size(); ++index) {
        const std::uint32_t count = lines.counts[index];
        const auto outline = Paths2DClient::Outline::toC({.points = rest.first(count), .closed = lines.closed[index] != 0});
        outlines.write(outlines.user, &outline);
        rest = rest.subspan(count);
    }
}

void Paths2DService::draft(const Paths2DClient::Commands& commands) {
    std::span<const HaylenVec2> points = commands.points;
    std::span<const HaylenGraphics2DPaths2DArc> arcs = commands.arcs;
    drafted.clear();
    for (const std::uint32_t command : commands.verbs) {
        const auto verb = core::ContractEnums::convert<Path2D::Verb>(static_cast<Paths2DClient::Verb>(command), "command of a path");
        const std::size_t taken = kPoints[static_cast<std::size_t>(verb)];
        const std::size_t turned = verb == Path2D::Verb::Arc ? 1 : 0;
        if (taken > points.size() || turned > arcs.size()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "The commands of the path take more points or arcs than it lists. A move and a line take 1 point, a quadratic curve 2, a cubic curve 3, and an arc takes 1 of the arcs.");
        }

        draftCommand(verb, points.data(), arcs.data());
        points = points.subspan(taken);
        arcs = arcs.subspan(turned);
    }

    if (!points.empty() || !arcs.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The commands of the path leave {} points and {} arcs over. List exactly as many as they take.", points.size(), arcs.size()));
    }
}

// The path refuses a command that has nothing to go on from and a value that is not finite.
void Paths2DService::draftCommand(Path2D::Verb verb, const HaylenVec2* points, const HaylenGraphics2DPaths2DArc* arc) {
    // clang-format off
    const auto point = [points](std::size_t index) {
        return core::ContractValues::fromC(points[index]);
    };
    // clang-format on
    try {
        switch (verb) {
        case Path2D::Verb::Move:
            drafted.moveTo(point(0));
            break;
        case Path2D::Verb::Line:
            drafted.lineTo(point(0));
            break;
        case Path2D::Verb::Quadratic:
            drafted.quadraticTo(point(0), point(1));
            break;
        case Path2D::Verb::Cubic:
            drafted.cubicTo(point(0), point(1), point(2));
            break;
        case Path2D::Verb::Arc:
            drafted.arc(core::ContractValues::fromC(arc->center), arc->radius, arc->startAngle, arc->sweep);
            break;
        case Path2D::Verb::Close:
            drafted.close();
            break;
        }
    } catch (const std::logic_error& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

} // namespace haylen::graphics2d
