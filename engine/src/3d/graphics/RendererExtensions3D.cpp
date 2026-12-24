#include "3d/graphics/RendererExtensions3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/graphics/ToneVariants3D.hpp"

namespace haylen::graphics3d {

void RendererExtensions3D::addBuiltInToneMappings() {
    for (const std::string_view name : kBuiltInToneMappings) {
        static_cast<void>(ToneEntry::connect(toneMappings, std::string(name), graphics::Shader(), {}, "tone mapping"));
    }
}

void RendererExtensions3D::loadToneMappings() {
    for (const std::string_view name : kBuiltInToneMappings) {
        graphics::Shader& tone = toneMappings.find(name)->second->value;
        tone = shared.shaders.get(std::format("tone3d-{}", name));
        tone.prepare(shared.device);
    }
}

// A view takes the passes whose connections are not blocked, in the order of their names, and keeps their materials for its frame.
void RendererExtensions3D::takePasses(ViewState3D& view) const {
    view.passes.clear();
    for (const auto& [name, entry] : passes) {
        if (entry->isConnected() && !entry->isBlocked()) {
            view.passes.push_back({.material = entry->value.material, .layers = entry->value.layers, .tags = entry->value.tags, .overlay = entry->value.point == Renderer3D::PassOptions::Point::Overlay});
        }
    }
}

core::Connection RendererExtensions3D::addEffect(std::string name, std::shared_ptr<ViewEffect3D> effect, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("An effect of 3D views needs a name.");
    }

    if (!effect) {
        throw std::invalid_argument(std::format("The effect of 3D views \"{}\" needs an effect to run.", name));
    }

    return EffectEntry::connect(effects, std::move(name), std::move(effect), std::move(owner), "effect");
}

core::Connection RendererExtensions3D::addAntialiasing(std::string name, std::shared_ptr<Antialiasing3D> antialiasing, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("An antialiasing of 3D views needs a name.");
    }

    if (!antialiasing) {
        throw std::invalid_argument(std::format("The antialiasing of 3D views \"{}\" needs a method to run.", name));
    }

    return AntialiasingEntry::connect(antialiasings, std::move(name), std::move(antialiasing), std::move(owner), "antialiasing");
}

core::Connection RendererExtensions3D::addPostEffect(std::string name, std::shared_ptr<PostEffect3D> effect, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("An effect of the lens of 3D views needs a name.");
    }

    if (!effect) {
        throw std::invalid_argument(std::format("The effect of the lens of 3D views \"{}\" needs an effect to run.", name));
    }

    return PostEffectEntry::connect(postEffects, std::move(name), std::move(effect), std::move(owner), "effect of the lens");
}

std::shared_ptr<PostEffect3D> RendererExtensions3D::findPostEffect(std::string_view name) const {
    const auto found = postEffects.find(name);
    if (found == postEffects.end() || !found->second->isConnected()) {
        return nullptr;
    }

    return found->second->value;
}

// A tone mapping holds the thirty-two programs of the output of a view, which every source of `haylen/3d/output3d.glsl` compiles into, and an app that leaves out `stereoViews` carries only the sixteen of them that show no layer of a pair of eyes.
core::Connection RendererExtensions3D::addToneMapping(std::string name, graphics::Shader shader, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A tone mapping of 3D views needs a name.");
    }

    const std::vector<std::string> programs = shader.isValid() ? shader.getSourcePrograms() : std::vector<std::string>();
    const bool stereo = shared.shaders.getFeatures().has("stereoViews");
    std::array<std::string_view, ToneVariants3D::kOutputFeatures.size()> features{};
    for (unsigned variant = 0; variant < ToneVariants3D::kOutputVariants; ++variant) {
        if (!stereo && (variant & ToneVariants3D::kLayerOutput) != 0) {
            continue;
        }

        if (programs.size() != 1 || !shader.findVariant(programs.front(), ToneVariants3D::getOutputFeatures(variant, features))) {
            throw std::invalid_argument(std::format("The shader of the tone mapping of 3D views \"{}\" holds no variant of one program with the features of a color table, an automatic exposure, added light, a layer of a pair of eyes and the light of surfaces without tone mapping. Compile a source that includes \"haylen/3d/output3d.glsl\", which makes the thirty-two variants of a tone mapping.", name));
        }
    }

    shader.prepare(shared.device);
    return ToneEntry::connect(toneMappings, std::move(name), std::move(shader), std::move(owner), "tone mapping");
}

core::Connection RendererExtensions3D::addPass(std::string name, Renderer3D::PassOptions options, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A pass of 3D views needs a name.");
    }

    if (!options.material.isValid()) {
        throw std::invalid_argument(std::format("The pass of 3D views \"{}\" needs a material to draw with.", name));
    }

    if (options.layers == 0) {
        throw std::invalid_argument(std::format("The pass of 3D views \"{}\" needs at least one layer of the mesh instances it draws.", name));
    }

    if (std::ranges::any_of(options.tags, [](const std::string& tag) { return tag.empty(); })) {
        throw std::invalid_argument(std::format("A tag of the pass of 3D views \"{}\" must hold a name, such as \"water\".", name));
    }

    return PassEntry::connect(passes, std::move(name), std::move(options), std::move(owner), "pass");
}

} // namespace haylen::graphics3d
