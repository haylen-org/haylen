#include "RetroScreen.hpp"

#include <memory>
#include <string>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/Shader.hpp"

namespace retro {

void RetroScreen::define(haylen::core::PluginDefinition& definition) {
    definition.setId("app.retro-screen");
    definition.setName("Retro screen");
    definition.require(haylen::graphics3d::Graphics3DPlugin::kService, graphics3d);
}

// The material runs the shader of the app with its values, and the renderer keeps it under its name until the plugin stops.
void RetroScreen::start(haylen::core::Engine& engine) {
    using haylen::graphics3d::PostMaterial3D;
    const haylen::graphics::Shader shader = engine.getAssets().load<haylen::graphics::Shader>("shader", "shaders/retro-screen.shader");
    const auto material = std::make_shared<PostMaterial3D>(engine.getGraphics(), PostMaterial3D::Options{.shader = shader});
    material->set("strength", kStrength);
    material->set("lines", kLines);
    material->set("bleed", kBleed);

    haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getRenderer();
    renderer.addPostEffect(std::string(kEffect), material, getLifetime());
}

} // namespace retro
