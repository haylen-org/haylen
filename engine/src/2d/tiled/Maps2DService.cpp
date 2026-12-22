#include "2d/tiled/Maps2DService.hpp"

#include <array>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/tiled/Layer.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Object.hpp"
#include "haylen/2d/tiled/Property.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::tiled {

// The maps whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle Maps2DService::load(std::string_view path, HaylenOwner owner) {
    std::erase_if(maps, [](const auto& entry) { return entry.second.owner.isEnded(); });
    std::shared_ptr<Map2D> map;
    try {
        map = engine->getAssets().load<std::shared_ptr<Map2D>>("tiled", path);
    } catch (const assets::LoadError& error) {
        const bool absent = error.getProblem() == assets::LoadError::Problem::Missing || error.getProblem() == assets::LoadError::Problem::NotLocal;
        throw core::ContractError(absent ? HAYLEN_RESULT_NOT_FOUND : HAYLEN_RESULT_FAILED, error.what());
    }

    const HaylenHandle handle = next++;
    maps.emplace(handle, Held{.map = std::move(map), .owner = engine->getKernel().getLifetimes().toLifetime(owner)});
    return handle;
}

void Maps2DService::release(HaylenHandle map) {
    static_cast<void>(find(map));
    maps.erase(map);
}

Maps2DClient::Info Maps2DService::getInfo(HaylenHandle map) {
    const Map2D& found = find(map);
    return {.columns = found.width, .rows = found.height, .tileSize = found.tileSize, .infinite = found.infinite, .revision = found.getRevision(), .next = nullptr};
}

std::uint32_t Maps2DService::getTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row) {
    const Map2D& found = find(map);
    try {
        return found.getTile(layer, column, row);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, error.what());
    }
}

void Maps2DService::setTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row, std::uint32_t gid) {
    Map2D& found = find(map);
    const Layer* tiles = found.findLayer(layer);
    if (tiles == nullptr || tiles->kind != Layer::Kind::Tile) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The map has no tile layer named \"{}\".", layer));
    }

    try {
        found.setTile(layer, column, row, gid);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Maps2DService::getObjects(HaylenHandle map, std::string_view layer, HaylenSink objects) {
    const Map2D& found = find(map);
    if (!layer.empty()) {
        const Layer* holder = found.findLayer(layer);
        if (holder == nullptr || holder->kind != Layer::Kind::Object) {
            throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The map has no object layer named \"{}\".", layer));
        }
    }

    // clang-format off
    found.forEachObject(layer, [&objects](const Object& object, math::Vec2 position) {
        core::Json values = core::Json::object();
        for (const Property& property : object.properties.getItems()) {
            values[property.name] = property.value;
        }

        const Maps2DClient::Object item{
            .id = object.id,
            .name = object.name,
            .type = object.type,
            .position = position,
            .size = object.size,
            .rotation = object.rotation,
            .gid = object.gid,
            .visible = object.visible,
            .properties = core::VariantJson::fromJson(values),
            .next = nullptr,
        };
        const HaylenTiledMaps2DObject written = Maps2DClient::Object::toC(item);
        objects.write(objects.user, &written);
    });
    // clang-format on
}

const core::Variant& Maps2DService::getProperty(HaylenHandle map, std::string_view name) {
    const Property* found = find(map).properties.find(name);
    property = found == nullptr ? core::Variant() : core::VariantJson::fromJson(found->value);
    return property;
}

math::Vec2 Maps2DService::cellToWorld(HaylenHandle map, std::int32_t column, std::int32_t row) {
    return find(map).cellToWorld(column, row);
}

Maps2DClient::Cell Maps2DService::worldToCell(HaylenHandle map, math::Vec2 position) {
    const std::array<int, 2> cell = find(map).worldToCell(position);
    return {.column = cell[0], .row = cell[1], .next = nullptr};
}

Map2D& Maps2DService::find(HaylenHandle map) {
    const auto found = maps.find(map);
    if (found == maps.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The map {} was released or its owner ended.", map));
    }

    return *found->second.map;
}

} // namespace haylen::tiled
