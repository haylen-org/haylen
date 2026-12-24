#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics {

// Finds what the handles of `haylen.graphics.Textures` and `haylen.graphics.RenderTargets` name for the services of other contexts, through the plugin that provides each service. Each one throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a handle that was released or whose owner ended.
class ContractTextures final {
  public:
    [[nodiscard]] static Texture getTexture(const core::Engine& engine, HaylenHandle texture);
    [[nodiscard]] static RenderTarget getTarget(const core::Engine& engine, HaylenHandle target);

    // Hands a texture of the engine to a plugin, such as the picture of a video or the surface of an embedded app, as a handle under an owner that the plugin releases.
    [[nodiscard]] static HaylenHandle share(core::Engine& engine, Texture texture, HaylenOwner owner);
};

} // namespace haylen::graphics
