#pragma once

#include <cstdint>
#include <string_view>

#include "core/SharedEntries.hpp"
#include "haylen/2d/animation/SpriteAnimator2D.hpp"
#include "haylen/2d/animation/SpriteAnimators2DClient.hpp"
#include "haylen/2d/animation/SpriteAnimators2DProvider.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

class Graphics2DPlugin;

// The provider of `haylen.animation2d.SpriteAnimators2D`, which makes the sprite animators of plugins, keeps them by their handles until they are released or their owners end, and shows their frames in the `sprite2d` components of nodes.
class SpriteAnimators2DService final : public animation2d::SpriteAnimators2DProvider {
  public:
    explicit SpriteAnimators2DService(const Graphics2DPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose worlds hold the nodes, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const animation2d::SpriteAnimators2DClient::Options& options) override;
    void add(HaylenHandle animator, std::string_view name, HaylenHandle atlas, std::string_view animation) override;
    void play(HaylenHandle animator, std::string_view name) override;
    void restart(HaylenHandle animator, std::string_view name) override;
    void queue(HaylenHandle animator, std::string_view name) override;
    void clearQueue(HaylenHandle animator) override;
    void pause(HaylenHandle animator) override;
    void resume(HaylenHandle animator) override;
    void setTime(HaylenHandle animator, double time) override;
    void setSpeed(HaylenHandle animator, float speed) override;
    void setPivot(HaylenHandle animator, math::Vec2 pivot) override;
    void update(HaylenHandle animator, float deltaSeconds) override;
    void step(HaylenHandle animator, std::uint32_t ticks) override;
    [[nodiscard]] animation2d::SpriteAnimators2DClient::State getState(HaylenHandle animator) override;
    void show(HaylenHandle animator, std::uint64_t tree, std::uint64_t node) override;
    [[nodiscard]] animation2d::SpriteAnimators2DClient::Frame getFrame(HaylenHandle animator) override;
    [[nodiscard]] HaylenHandle getTexture(HaylenHandle animator, HaylenOwner owner) override;
    void getBoxes(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink boxes) override;
    void getPoints(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink points) override;
    [[nodiscard]] HaylenHandle makeStateGraphPlayer(HaylenHandle animator, HaylenHandle graph, HaylenOwner owner) override;
    void listen(HaylenHandle animator, animation2d::SpriteAnimators2DClient::Event event, HaylenCallback heard, HaylenOwner owner) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle animator) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle animator) override;

  private:
    // Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` when the animation that plays counts the other unit.
    static void requireTicks(const animation2d::SpriteAnimator2D& animator, bool ticks);

    // Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for an animator that played nothing yet.
    [[nodiscard]] static const animation2d::SpriteFrame2D& requireFrame(const animation2d::SpriteAnimator2D& animator);

    // The `sprite2d` component of a node. Throws as `nodes::NodeKeys::requireComponent` does.
    [[nodiscard]] nodes::Component requireSprite(std::uint64_t tree, std::uint64_t node) const;

    // The sprite of the component of a node, or for the node 0 a sprite at the origin that shows the frame.
    [[nodiscard]] Sprite2D findSprite(const animation2d::SpriteAnimator2D& animator, std::uint64_t tree, std::uint64_t node) const;

    const Graphics2DPlugin& plugin;
    core::Engine* engine = nullptr;
    core::SharedEntries<animation2d::SpriteAnimator2D> animators{"sprite animator"};
};

} // namespace haylen::graphics2d
