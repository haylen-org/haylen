#include "2d/graphics/Canvases2DService.hpp"

#include <stdexcept>

#include "2d/graphics/DrawLists2DService.hpp"
#include "core/ContractEnums.hpp"
#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::graphics2d {

void Canvases2DService::beginScreen(const Canvases2DClient::Canvas& canvas) {
    const Renderer2D::CanvasOptions options = toOptions(canvas);
    try {
        renderer.beginScreen(options);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Canvases2DService::beginWorld(const Canvases2DClient::Camera& camera, const Canvases2DClient::Canvas& canvas) {
    if (!(camera.zoom > 0.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The zoom of the camera of a canvas must be above 0.");
    }

    const Renderer2D::CanvasOptions options = toOptions(canvas);
    Camera view;
    view.position = camera.position;
    view.rotation = camera.rotation;
    view.setZoom({camera.zoom, camera.zoom});
    try {
        renderer.beginWorld(view, options);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Canvases2DService::draw(HaylenHandle list) {
    const DrawList2D& draws = lists.getClosed(list);
    try {
        renderer.drawList(draws);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

Renderer2D::CanvasOptions Canvases2DService::toOptions(const Canvases2DClient::Canvas& canvas) {
    return {.sort = core::ContractEnums::convert<Renderer2D::SortMode>(canvas.sort, "sort"), .order = canvas.order};
}

} // namespace haylen::graphics2d
