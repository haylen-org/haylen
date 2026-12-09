#include "haylen/plugins/Graphics3DPlugin.hpp"

#include <memory>
#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::plugins {

void Graphics3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.graphics3d");
    definition.setName("3D graphics");
    definition.provide(*this);
    definition.hook<&Graphics3DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Graphics3DPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&Graphics3DPlugin::renderOverlay>(core::Stages::kOverlay);
}

// The shader packages of 3D that the features of the app need start reading on the I/O pool.
void Graphics3DPlugin::start(core::Engine& engine) {
    shaders = std::make_unique<graphics3d::Shaders3D>(graphics3d::Features3D::readSection(engine.getConfig().graphics3d));
    shaders->load(engine);
    graphics::FrameComposer& composer = engine.getFrameComposer();
    renderer = std::make_unique<graphics3d::Renderer3D>(engine.getGraphics(), engine.getJobs(), composer, *shaders);
    composer.addSource(*renderer);
}

void Graphics3DPlugin::stop(core::Engine& engine) {
    if (renderer) {
        engine.getFrameComposer().removeSource(*renderer);
    }

    renderer.reset();
    shaders.reset();
}

// The exposure adapts in the real time of the frame, so a paused or slowed game still lets an eye adapt, the effects of the lens follow the motion that the person asked the system for, and outlines take the density of the window.
void Graphics3DPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    renderer->setFrameSeconds(static_cast<float>(engine.getClock().getUnscaledDelta()));
    renderer->setReducedMotion(engine.getAccessibility().getSettings().reducedMotion);
    renderer->setPixelsPerPoint(engine.getWindow().getDpiScale());
}

void Graphics3DPlugin::renderOverlay(core::Engine&, const core::Plugin::StageContext&) {
    renderer->drawCaptures();
}

void Graphics3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Graphics3DPlugin::isMoving() const {
    return renderer && (renderer->isSettling() || renderer->isCapturing());
}

const graphics3d::Shaders3D& Graphics3DPlugin::getShaders() const {
    if (!shaders) {
        throw std::logic_error("The shaders of 3D exist only while their plugin runs.");
    }

    return *shaders;
}

graphics3d::Renderer3D& Graphics3DPlugin::getRenderer() const {
    if (!renderer) {
        throw std::logic_error("The 3D renderer draws only while its plugin runs.");
    }

    return *renderer;
}

} // namespace haylen::plugins
