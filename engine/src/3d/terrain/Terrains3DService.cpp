#include "3d/terrain/Terrains3DService.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <optional>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractViews.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::terrain3d {

HaylenHandle Terrains3DService::create(HaylenOwner owner, const Terrains3DClient::Options& options) {
    const Terrain3D::Options defaults;
    const Terrain3D::Options made{
        .resolution = options.resolution == 0 ? defaults.resolution : graphics::DeviceCalls::toInt(options.resolution),
        .size = options.size == 0.0F ? defaults.size : options.size,
        .height = options.height == 0.0F ? defaults.height : options.height,
        .position = options.position,
        .chunkCells = options.chunkCells == 0 ? defaults.chunkCells : graphics::DeviceCalls::toInt(options.chunkCells),
        .layers = options.layers == 0 ? defaults.layers : graphics::DeviceCalls::toInt(options.layers),
        .densityMaps = graphics::DeviceCalls::toInt(options.densityMaps),
    };
    return add(core::ContractError::asInvalidResult([&made] { return std::make_shared<Terrain3D>(made); }), owner);
}

Terrains3DClient::Description Terrains3DService::describe(HaylenHandle terrain) {
    const Terrain3D& described = *find(terrain);
    const Terrain3D::Options& options = described.getOptions();
    return {
        .options =
            {
                .resolution = static_cast<std::uint32_t>(options.resolution),
                .size = options.size,
                .height = options.height,
                .position = options.position,
                .chunkCells = static_cast<std::uint32_t>(options.chunkCells),
                .layers = static_cast<std::uint32_t>(options.layers),
                .densityMaps = static_cast<std::uint32_t>(options.densityMaps),
            },
        .spacing = described.getSpacing(),
        .bounds = described.getBounds(),
        .holes = static_cast<std::uint32_t>(described.getHoleCount()),
        .revision = described.getRevision(),
        .shapeRevision = described.getShapeRevision(),
    };
}

void Terrains3DService::setPosition(HaylenHandle terrain, math::Vec3 position) {
    Terrain3D& moved = *find(terrain);
    core::ContractError::asInvalidResult([&] { moved.setPosition(position); });
}

void Terrains3DService::setOfComponent(HaylenHandle terrain, std::uint64_t tree, std::uint64_t node) {
    const nodes::Component component = nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getTerrainType());
    std::shared_ptr<Terrain3D> shown = terrain == 0 ? nullptr : find(terrain);
    core::ContractError::asInvalidResult([&] { plugin.setTerrain(component, std::move(shown)); });
}

HaylenHandle Terrains3DService::getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) {
    std::shared_ptr<Terrain3D> shown = plugin.getTerrain(nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getTerrainType()));
    if (!shown) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The component of the node {} holds no terrain. Give it one or the path of its file.", node));
    }

    return add(std::move(shown), owner);
}

void Terrains3DService::setMaterialOfComponent(HaylenHandle material, std::uint64_t tree, std::uint64_t node) {
    const nodes::Component component = nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getTerrainType());
    const auto& look = *static_cast<const graphics3d::Material3D*>(materials.getInstance(material).pointer);
    core::ContractError::asInvalidResult([&] { plugin.setMaterial(component, look); });
}

void Terrains3DService::readRegion(HaylenHandle terrain, const Terrains3DClient::Region& region, const Terrains3DClient::Samples& samples) {
    const Terrain3D& read = *find(terrain);
    const Terrain3D::Block block = toBlock(region);
    core::ContractError::asInvalidResult([&] { read.readRegion(block, held); });
    copy(held, readViews(read, block, samples));
}

void Terrains3DService::writeRegion(HaylenHandle terrain, const Terrains3DClient::Region& region, const Terrains3DClient::Samples& samples, const Terrains3DClient::Samples& before) {
    Terrain3D& written = *find(terrain);
    const Terrain3D::Block block = toBlock(region);
    const Views views = readViews(written, block, samples);
    const Views kept = readViews(written, block, before);
    given.column = block.column;
    given.row = block.row;
    given.columns = block.columns;
    given.rows = block.rows;
    given.heights.assign(views.heights.begin(), views.heights.end());
    given.holes.assign(views.holes.begin(), views.holes.end());
    given.weights.assign(views.weights.begin(), views.weights.end());
    given.density.assign(views.density.begin(), views.density.end());

    const bool undoable = !kept.heights.empty() || !kept.holes.empty() || !kept.weights.empty() || !kept.density.empty();
    core::ContractError::asInvalidResult([&] { written.writeRegion(given, undoable ? &held : nullptr); });
    if (undoable) {
        copy(held, kept);
    }
}

Terrains3DClient::Region Terrains3DService::findBrushed(HaylenHandle terrain, const Terrains3DClient::Brush& brush) {
    const Terrain3D& read = *find(terrain);
    const Terrain3D::Block block = core::ContractError::asInvalidResult([&] { return read.findBrushed(toBrush(brush)); });
    return {.column = static_cast<std::uint32_t>(block.column), .row = static_cast<std::uint32_t>(block.row), .columns = static_cast<std::uint32_t>(block.columns), .rows = static_cast<std::uint32_t>(block.rows)};
}

void Terrains3DService::applyBrush(HaylenHandle terrain, const Terrains3DClient::Brush& brush) {
    Terrain3D& changed = *find(terrain);
    core::ContractError::asInvalidResult([&] { changed.applyBrush(toBrush(brush)); });
}

float Terrains3DService::getHeight(HaylenHandle terrain, float x, float z) {
    const std::optional<float> height = find(terrain)->getHeight(x, z);
    if (!height) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The terrain has no ground at this place, which lies outside of it or over a hole.");
    }

    return *height;
}

math::Vec3 Terrains3DService::getNormal(HaylenHandle terrain, float x, float z) {
    const std::optional<math::Vec3> normal = find(terrain)->getNormal(x, z);
    if (!normal) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The terrain has no ground at this place, which lies outside of it or over a hole.");
    }

    return *normal;
}

Terrains3DClient::Hit Terrains3DService::raycast(HaylenHandle terrain, math::Vec3 origin, math::Vec3 direction, float maxDistance) {
    const Terrain3D& read = *find(terrain);
    if (!origin.isFinite() || !direction.isFinite() || direction == math::Vec3{} || !(maxDistance >= 0.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A ray needs a finite origin, a finite direction longer than 0 and a length of 0 or more.");
    }

    const float length = maxDistance == 0.0F ? std::numeric_limits<float>::infinity() : maxDistance;
    const std::optional<math::RayHit3D> hit = read.raycast({.origin = origin, .direction = direction.getNormalized(), .length = length});
    if (!hit) {
        return {};
    }

    return {.hit = true, .point = hit->point, .normal = hit->normal, .distance = hit->distance};
}

HaylenInstance Terrains3DService::getInstance(HaylenHandle terrain) {
    return {.type = engine->getTypes().get<Terrain3D>().getId(), .pointer = find(terrain).get()};
}

HaylenHandle Terrains3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Terrain3D>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no terrain. Hand over an object of the registered type \"Terrain3D\".");
    }

    return add(static_cast<Terrain3D*>(instance.pointer)->shared_from_this(), owner);
}

void Terrains3DService::release(HaylenHandle terrain) {
    terrains.remove(terrain, std::format("The terrain {}", terrain));
}

HaylenHandle Terrains3DService::add(std::shared_ptr<Terrain3D> terrain, HaylenOwner owner) {
    return terrains.add(std::move(terrain), engine->getKernel().getLifetimes().toLifetime(owner));
}

const std::shared_ptr<Terrain3D>& Terrains3DService::find(HaylenHandle terrain) const {
    const std::shared_ptr<Terrain3D>* const found = terrains.find(terrain);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The terrain {} was released or its owner ended.", terrain));
    }

    return *found;
}

Terrain3D::Block Terrains3DService::toBlock(const Terrains3DClient::Region& region) noexcept {
    return {.column = graphics::DeviceCalls::toInt(region.column), .row = graphics::DeviceCalls::toInt(region.row), .columns = graphics::DeviceCalls::toInt(region.columns), .rows = graphics::DeviceCalls::toInt(region.rows)};
}

Terrain3D::Brush Terrains3DService::toBrush(const Terrains3DClient::Brush& brush) {
    return {
        .kind = core::ContractEnums::convert<Terrain3D::BrushKind>(brush.kind, "kind of a brush"),
        .center = brush.center,
        .radius = brush.radius,
        .strength = brush.strength,
        .falloff = brush.falloff,
        .target = brush.target,
        .layer = graphics::DeviceCalls::toInt(brush.layer),
    };
}

Terrains3DService::Views Terrains3DService::readViews(const Terrain3D& terrain, const Terrain3D::Block& block, const Terrains3DClient::Samples& samples) {
    const Terrain3D::Options& options = terrain.getOptions();
    const std::size_t count = static_cast<std::size_t>(std::clamp(block.columns, 0, options.resolution)) * static_cast<std::size_t>(std::clamp(block.rows, 0, options.resolution));
    Views views;
    if (samples.heights != nullptr) {
        views.heights = core::ContractViews::getFloats(samples.heights, "The heights of a region");
        checkSize(views.heights.size(), count, "heights");
    }

    if (samples.holes != nullptr) {
        views.holes = core::ContractViews::getBytes(samples.holes, "The holes of a region");
        checkSize(views.holes.size(), count, "holes");
    }

    if (samples.weights != nullptr) {
        views.weights = core::ContractViews::getBytes(samples.weights, "The weights of a region");
        checkSize(views.weights.size(), count * static_cast<std::size_t>(options.layers), "weights");
    }

    if (samples.density != nullptr) {
        views.density = core::ContractViews::getBytes(samples.density, "The density values of a region");
        checkSize(views.density.size(), count * static_cast<std::size_t>(options.densityMaps), "density values");
    }

    return views;
}

void Terrains3DService::checkSize(std::size_t given, std::size_t expected, std::string_view what) {
    if (given != expected) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} of this region of the terrain take {} values, and the view holds {}.", what, expected, given));
    }
}

void Terrains3DService::copy(const Terrain3D::Edit& edit, const Views& views) {
    std::ranges::copy_n(edit.heights.begin(), static_cast<std::ptrdiff_t>(views.heights.size()), views.heights.begin());
    std::ranges::copy_n(edit.holes.begin(), static_cast<std::ptrdiff_t>(views.holes.size()), views.holes.begin());
    std::ranges::copy_n(edit.weights.begin(), static_cast<std::ptrdiff_t>(views.weights.size()), views.weights.begin());
    std::ranges::copy_n(edit.density.begin(), static_cast<std::ptrdiff_t>(views.density.size()), views.density.begin());
}

} // namespace haylen::terrain3d
