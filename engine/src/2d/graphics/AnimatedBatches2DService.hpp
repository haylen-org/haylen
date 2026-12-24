#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "core/SharedEntries.hpp"
#include "haylen/2d/animation/BatchAnimator2D.hpp"
#include "haylen/2d/graphics/AnimatedBatch2D.hpp"
#include "haylen/2d/graphics/AnimatedBatches2DClient.hpp"
#include "haylen/2d/graphics/AnimatedBatches2DProvider.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/graphics/SpriteLayout2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/graphics/Texture.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

class Materials2DService;

// The provider of `haylen.graphics2d.AnimatedBatches2D`, which makes the animated batches of plugins, keeps them by their handles until they are released or their owners end, and draws them into the open canvas. A call checks everything it takes before the batch changes, so a call that fails leaves the batch as it was.
class AnimatedBatches2DService final : public AnimatedBatches2DProvider {
  public:
    AnimatedBatches2DService(Renderer2D& target, const Materials2DService& shading) noexcept : renderer(target), materials(shading) {}

    // Takes the engine, whose atlases, textures and jobs the batches use, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] AnimatedBatches2DClient::Sprite getDefaults() noexcept override;
    [[nodiscard]] AnimatedBatches2DClient::Draw getDefaultDraw() noexcept override;
    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const AnimatedBatches2DClient::Options& options) override;
    void addAnimation(HaylenHandle batch, std::string_view name, HaylenHandle atlas, std::string_view animation) override;
    void getAnimations(HaylenHandle batch, HaylenSink animations) override;
    void reserve(HaylenHandle batch, std::uint32_t count) override;
    [[nodiscard]] std::uint32_t add(HaylenHandle batch, const AnimatedBatches2DClient::Sprite& sprite, std::uint32_t count) override;
    void set(HaylenHandle batch, std::uint32_t sprite, const AnimatedBatches2DClient::Sprite& value) override;
    [[nodiscard]] AnimatedBatches2DClient::Sprite get(HaylenHandle batch, std::uint32_t sprite) override;
    [[nodiscard]] AnimatedBatches2DClient::State getState(HaylenHandle batch, std::uint32_t sprite) override;
    [[nodiscard]] std::uint32_t getCount(HaylenHandle batch) override;
    void remove(HaylenHandle batch, std::span<const std::uint32_t> sprites) override;
    void clear(HaylenHandle batch) override;
    void writeFields(HaylenHandle batch, std::span<const std::uint32_t> fields, std::uint32_t first, varn_dataview* values) override;
    void readFields(HaylenHandle batch, std::span<const std::uint32_t> fields, std::uint32_t first, varn_dataview* values) override;
    void setSpeeds(HaylenHandle batch, std::uint32_t first, std::span<const float> speeds) override;
    void setScales(HaylenHandle batch, std::uint32_t first, std::span<const HaylenVec2> scales) override;
    void setPartColors(HaylenHandle batch, std::uint32_t first, std::span<const HaylenGraphics2DAnimatedBatches2DPartColors> colors) override;
    void play(HaylenHandle batch, std::span<const std::uint32_t> sprites, std::string_view animation) override;
    void restart(HaylenHandle batch, std::span<const std::uint32_t> sprites, std::string_view animation) override;
    void seek(HaylenHandle batch, std::uint32_t first, std::span<const double> times) override;
    void update(HaylenHandle batch, float deltaSeconds) override;
    void step(HaylenHandle batch, std::uint32_t ticks) override;
    void listen(HaylenHandle batch, HaylenCallback heard, HaylenOwner owner) override;
    void draw(HaylenHandle batch, const AnimatedBatches2DClient::Draw& options) override;
    [[nodiscard]] HaylenHandle makeStateGraphPlayer(HaylenHandle batch, std::uint32_t sprite, HaylenHandle graph, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle getTexture(HaylenHandle batch, HaylenOwner owner) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle batch) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle batch) override;

  private:
    // Each check throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for what the batch does not take.
    static void requireSprites(const AnimatedBatch2D& batch, std::span<const std::uint32_t> sprites);
    static void requireRange(const AnimatedBatch2D& batch, std::uint32_t first, std::size_t count);
    static void requireAnimation(const AnimatedBatch2D& batch, std::string_view name);
    static void requireFinite(std::span<const float> values, std::string_view what);
    static void requireFinite(std::span<const double> values, std::string_view what);
    static void requireNumbers(bool finite, std::string_view what);

    [[nodiscard]] static SpriteInstance2D toInstance(const AnimatedBatches2DClient::Sprite& sprite);
    [[nodiscard]] static SpriteLayout2D toLayout(std::span<const std::uint32_t> fields);
    [[nodiscard]] DrawOrder2D toOrder(const AnimatedBatches2DClient::Draw& options) const;
    [[nodiscard]] graphics::Texture findTexture(HaylenHandle texture) const;

    static void playAll(AnimatedBatch2D& batch, std::span<const std::uint32_t> sprites, std::string_view animation, bool restart);

    // The animator of a batch, which keeps the batch alive.
    [[nodiscard]] static std::shared_ptr<animation2d::BatchAnimator2D> shareAnimator(const std::shared_ptr<AnimatedBatch2D>& batch);

    Renderer2D& renderer;
    const Materials2DService& materials;
    core::Engine* engine = nullptr;
    core::SharedEntries<AnimatedBatch2D> batches{"animated batch"};

    // Kept from call to call, so a crowd that loses sprites in every frame allocates nothing once it has grown.
    std::vector<std::uint32_t> removed;
};

} // namespace haylen::graphics2d
