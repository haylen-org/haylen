#include "haylen/graphics/ContractTextures.hpp"

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/graphics/TexturesClient.hpp"

namespace haylen::graphics {

// The object of an instance lives only as long as its handle, so the copy shares the texture from here on.
Texture ContractTextures::getTexture(const core::Engine& engine, HaylenHandle texture) {
    return *static_cast<const Texture*>(engine.getClient<TexturesClient>().getInstance(texture).pointer);
}

RenderTarget ContractTextures::getTarget(const core::Engine& engine, HaylenHandle target) {
    return *static_cast<const RenderTarget*>(engine.getClient<RenderTargetsClient>().getInstance(target).pointer);
}

} // namespace haylen::graphics
