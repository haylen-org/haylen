#include "2d/graphics/TileMaps2DService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Maps2DClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::graphics2d {

// The object of an instance lives only as long as its handle, so the drawing shares the map from here on.
HaylenHandle TileMaps2DService::create(HaylenOwner owner, const TileMaps2DClient::Options& options) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const HaylenInstance instance = engine->getClient<tiled::Maps2DClient>().getInstance(options.map);
    std::shared_ptr<const tiled::Map2D> map = static_cast<const tiled::Map2D*>(instance.pointer)->shared_from_this();
    return drawings.add(std::make_shared<TileMapRenderer2D>(std::move(map)), lifetime);
}

void TileMaps2DService::update(HaylenHandle drawing, float seconds) {
    TileMapRenderer2D& map = get(drawing);
    core::ContractError::asInvalidResult([&] { map.update(seconds); });
}

void TileMaps2DService::draw(HaylenHandle drawing, const TileMaps2DClient::Draw& options) {
    TileMapRenderer2D& map = get(drawing);
    if (!options.mapLayer.empty() && map.getMap().findLayer(options.mapLayer) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The map has no layer named \"{}\".", options.mapLayer));
    }

    // The texts of the map draw with the default font that the app has now, and a map without texts needs none.
    if (text::FontLibrary* fonts = engine->findService<text::FontLibrary>()) {
        map.setFont(fonts->getDefaultFont());
    }

    const TileMapRenderer2D::DrawOptions placed{.order = {.layer = options.layer, .depth = options.depth}, .offset = options.position, .ysort = options.ysort};
    try {
        if (options.mapLayer.empty()) {
            map.draw(renderer, getView(), placed);
        } else {
            map.drawLayer(renderer, options.mapLayer, getView(), placed);
        }
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void TileMaps2DService::release(HaylenHandle drawing) {
    drawings.remove(drawing, std::format("The drawing {} of a map", drawing));
}

TileMapRenderer2D& TileMaps2DService::get(HaylenHandle drawing) const {
    const std::shared_ptr<TileMapRenderer2D>* found = drawings.find(drawing);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The drawing {} of a map was released or its owner ended.", drawing));
    }

    return **found;
}

TileMapRenderer2D::View TileMaps2DService::getView() const {
    const math::Rect2D shown = renderer.getCanvasBounds();
    const bool still = renderer.getCanvasKind() == Renderer2D::CanvasKind::Screen;
    return {.center = still ? math::Vec2{} : shown.getCenter(), .visible = renderer.getDrawBounds()};
}

} // namespace haylen::graphics2d
