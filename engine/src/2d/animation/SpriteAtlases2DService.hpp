#pragma once

#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/SharedEntries.hpp"
#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/animation/SpriteAtlases2DProvider.hpp"
#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::animation2d {

// The provider of `haylen.animation2d.SpriteAtlases2D`, which makes the sprite atlases of plugins and keeps them by their handles until they are released or their owners end.
class SpriteAtlases2DService final : public SpriteAtlases2DProvider {
  public:
    // Takes the engine, whose textures the atlases name the frames of, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const SpriteAtlases2DClient::Options& options) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle atlas) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle atlas) override;

  private:
    using NamedFrames = std::vector<std::pair<std::string, SpriteFrame2D>>;

    [[nodiscard]] static SpriteFrame2D toFrame(const SpriteAtlases2DClient::Frame& given);

    // Makes an animation over the frames of the atlas. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for one without frames or with a frame that the atlas lacks, and `std::invalid_argument` for a frame that lasts no time.
    [[nodiscard]] static SpriteAnimation2D toAnimation(const SpriteAtlases2DClient::Animation& given, const NamedFrames& frames);

    core::Engine* engine = nullptr;
    core::SharedEntries<SpriteAtlas2D> atlases{"sprite atlas"};
};

} // namespace haylen::animation2d
