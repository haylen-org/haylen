#include "haylen/plugins/Graphics3DPlugin.hpp"

#include <memory>
#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::plugins {

void Graphics3DPlugin::start(core::Engine& engine) {
    graphics::FrameComposer& composer = engine.getFrameComposer();
    renderer = std::make_unique<graphics3d::Renderer3D>(engine.getGraphics(), engine.getJobs(), composer);
    composer.addSource(*renderer);
}

void Graphics3DPlugin::stop(core::Engine& engine) {
    if (renderer) {
        engine.getFrameComposer().removeSource(*renderer);
    }

    renderer.reset();
}

graphics3d::Renderer3D& Graphics3DPlugin::getRenderer() const {
    if (!renderer) {
        throw std::logic_error("The 3D renderer draws only while its plugin runs.");
    }

    return *renderer;
}

} // namespace haylen::plugins
