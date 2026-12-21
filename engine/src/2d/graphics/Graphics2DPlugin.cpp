#include "haylen/2d/graphics/Graphics2DPlugin.hpp"

#include <memory>
#include <stdexcept>
#include <string>

#include "haylen/2d/graphics/SceneTransition.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics2d {

void Graphics2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.graphics2d");
    definition.setName("2D graphics");
    definition.provide(*this);
}

void Graphics2DPlugin::start(core::Engine& engine) {
    graphics::FrameComposer& composer = engine.getFrameComposer();
    renderer = std::make_unique<Renderer2D>(engine.getGraphics(), engine.getJobs(), composer);
    screenCanvas = std::make_unique<ScreenCanvas2D>(*renderer);
    composer.addSource(*renderer);
    composer.setScreenCanvas(screenCanvas.get());

    core::SceneManager& scenes = engine.getService<core::SceneManager>();
    for (const auto& named : core::EnumNames<SceneTransition::Kind>::kNames) {
        // clang-format off
        effects.push_back(scenes.addEffect(std::string(named.first), [kind = named.second](const core::TransitionEffect::Options& options) {
            return std::make_shared<SceneTransition>(kind, options);
        }));
        // clang-format on
    }
}

void Graphics2DPlugin::stop(core::Engine& engine) {
    for (core::Connection& effect : effects) {
        effect.disconnect();
    }

    effects.clear();

    graphics::FrameComposer& composer = engine.getFrameComposer();
    composer.setScreenCanvas(nullptr);
    if (renderer) {
        composer.removeSource(*renderer);
    }

    screenCanvas.reset();
    renderer.reset();
}

Renderer2D& Graphics2DPlugin::getRenderer() const {
    if (!renderer) {
        throw std::logic_error("The 2D renderer draws only while its plugin runs.");
    }

    return *renderer;
}

} // namespace haylen::graphics2d
