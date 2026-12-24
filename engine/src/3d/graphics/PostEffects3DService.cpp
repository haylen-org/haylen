#include "3d/graphics/PostEffects3DService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/ContractShader3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::graphics3d {

// The renderer runs the effect while the entry lasts, and the end of the owner of the entry takes it out of the renderer.
HaylenHandle PostEffects3DService::add(std::string_view name, const PostEffects3DClient::Options& options, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    try {
        auto material = std::make_shared<PostMaterial3D>(engine->getGraphics(), toOptions(name, options));
        core::Connection connection = renderer.addPostEffect(std::string(name), material);
        return effects.add({.material = std::move(material), .connection = std::move(connection)}, lifetime);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void PostEffects3DService::remove(HaylenHandle effect) {
    effects.remove(effect, std::format("The effect {} of the post chain of 3D", effect));
}

void PostEffects3DService::set(HaylenHandle effect, std::string_view name, std::span<const float> values) {
    const Effect* found = effects.find(effect);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The effect {} of the post chain of 3D was removed or its owner ended.", effect));
    }

    try {
        found->material->set(name, values);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

PostMaterial3D::Options PostEffects3DService::toOptions(std::string_view name, const PostEffects3DClient::Options& options) {
    PostMaterial3D::Options made{.shader = ContractShader3D::parse(options.shader, name), .stage = core::ContractEnums::convert<PostEffect3D::Stage>(options.stage, "stage"), .passes = {}};
    made.passes.reserve(options.passes.size());
    for (const HaylenGraphics3DPostEffects3DPass& item : options.passes) {
        const PostEffects3DClient::Pass pass = PostEffects3DClient::Pass::fromC(item);
        PostMaterial3D::Pass& added = made.passes.emplace_back();
        added.scale = static_cast<int>(pass.scale);
        for (const HaylenString feature : pass.features) {
            added.features.emplace_back(core::ContractValues::fromC(feature));
        }
    }

    return made;
}

} // namespace haylen::graphics3d
