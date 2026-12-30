#include "2d/graphics/Canvases2DService.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "2d/graphics/ContractLights2D.hpp"
#include "2d/graphics/ContractOrder2D.hpp"
#include "2d/graphics/DrawLists2DService.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"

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
    const Renderer2D::CanvasOptions options = toOptions(canvas);
    const Camera2D view = toCamera(camera);
    try {
        renderer.beginWorld(view, options);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Canvases2DService::beginTarget(HaylenHandle target, const Canvases2DClient::Canvas& canvas) {
    const graphics::RenderTarget drawn = graphics::ContractTextures::getTarget(*engine, target);
    Camera2D view;
    view.position = drawn.getSize() * 0.5F;
    beginTarget(drawn, view, canvas);
}

void Canvases2DService::beginTargetWorld(HaylenHandle target, const Canvases2DClient::Camera& camera, const Canvases2DClient::Canvas& canvas) {
    beginTarget(graphics::ContractTextures::getTarget(*engine, target), toCamera(camera), canvas);
}

void Canvases2DService::beginTarget(const graphics::RenderTarget& target, const Camera2D& camera, const Canvases2DClient::Canvas& canvas) {
    const Renderer2D::CanvasOptions options = toOptions(canvas);
    try {
        renderer.beginTarget(target, camera, options);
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

Canvases2DClient::Placement Canvases2DService::getDefaultPlacement() noexcept {
    return {.scale = {1.0F, 1.0F}, .tint = math::Color::white(), .order = ContractOrder2D::getDefault()};
}

// A list that fails leaves the transform and the tint of the canvas as they were.
void Canvases2DService::drawPlaced(HaylenHandle list, const Canvases2DClient::Placement& placement) {
    const DrawList2D& draws = lists.getClosed(list);
    const DrawOrder2D order = ContractOrder2D::toOrder(placement.order);
    try {
        renderer.pushTransform(math::Transform2D::compose(placement.position, placement.rotation, placement.scale));
        renderer.pushTint(placement.tint);
        try {
            renderer.drawList(draws, order);
        } catch (...) {
            renderer.popTint();
            renderer.popTransform();
            throw;
        }

        renderer.popTint();
        renderer.popTransform();
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Canvases2DService::drawLight(const Canvases2DClient::Light& light) {
    const lighting2d::Light2D shone = ContractLights2D::toLight(*engine, light);
    try {
        renderer.drawLight(shone);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Canvases2DService::drawOccluder(const Canvases2DClient::Occluder& occluder) {
    ContractLights2D::writeOccluder(occluder, outline);
    try {
        renderer.drawOccluder(outline);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

Renderer2D::CanvasOptions Canvases2DService::toOptions(const Canvases2DClient::Canvas& canvas) {
    Renderer2D::CanvasOptions options{.sort = core::ContractEnums::convert<Renderer2D::SortMode>(canvas.sort, "sort"), .order = canvas.order};
    if (canvas.clear != math::Color::transparent()) {
        options.clear = canvas.clear;
    }

    if (canvas.lit) {
        options.ambientLight = canvas.ambientLight;
    }

    return options;
}

Camera2D Canvases2DService::toCamera(const Canvases2DClient::Camera& camera) {
    if (!(camera.zoom > 0.0F && std::isfinite(camera.zoom))) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The zoom of the camera of a canvas must be a finite number above 0.");
    }

    Camera2D view;
    view.position = camera.position;
    view.rotation = camera.rotation;

    // The limits of a camera belong to its app, so the view of a plugin takes the zoom as it is.
    view.setMaxZoom(std::max(view.getMaxZoom(), camera.zoom));
    view.setMinZoom(std::min(view.getMinZoom(), camera.zoom));
    view.setZoom({camera.zoom, camera.zoom});
    return view;
}

} // namespace haylen::graphics2d
