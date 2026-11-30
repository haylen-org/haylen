#include "haylen/plugins/Graphics2DPlugin.hpp"

#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::plugins {

void Graphics2DPlugin::start(core::Engine& engine) {
    graphics::FrameComposer& composer = engine.getFrameComposer();
    renderer = std::make_unique<graphics2d::Renderer2D>(engine.getGraphics(), engine.getJobs(), composer);
    screenCanvas = std::make_unique<graphics2d::ScreenCanvas2D>(*renderer);
    composer.addSource(*renderer);
    composer.setScreenCanvas(screenCanvas.get());
}

void Graphics2DPlugin::stop(core::Engine& engine) {
    graphics::FrameComposer& composer = engine.getFrameComposer();
    composer.setScreenCanvas(nullptr);
    if (renderer) {
        composer.removeSource(*renderer);
    }

    screenCanvas.reset();
    renderer.reset();
}

graphics2d::Renderer2D& Graphics2DPlugin::getRenderer() const {
    if (!renderer) {
        throw std::logic_error("The 2D renderer draws only while its plugin runs.");
    }

    return *renderer;
}

} // namespace haylen::plugins
