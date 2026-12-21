#pragma once

#include "haylen/math/Vec2.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"

namespace haylen::ui {

class Context;

// A layer that a plugin adds through `haylen.ui.Layers`, which hands the input it hears to the plugin and replays what the plugin painted in its turn.
class ContractLayer final : public Layer {
  public:
    ContractLayer(LayerClient layerClient, int layerOrder, Context& owner) noexcept : client(layerClient), order(layerOrder), context(owner) {}

    [[nodiscard]] int getOrder() const noexcept override {
        return order;
    }
    [[nodiscard]] bool hitTest(math::Vec2 point) const override;
    bool handlePointer(const PointerEvent& event) override;
    bool handleKey(const KeyEvent& event) override;
    bool handleAction(const ActionEvent& event) override;
    void draw(const DrawContext& drawing) override;
    [[nodiscard]] bool isAnimating() const override;

  private:
    [[nodiscard]] static LayerClient::PointerPhase toPhase(PointerEvent::Kind kind) noexcept;
    [[nodiscard]] static std::uint32_t toModifiers(const input::KeyModifiers& modifiers) noexcept;

    LayerClient client;
    int order;
    Context& context;

    // What the plugin painted in the last frame, whose storage the next frame reuses.
    DrawList list;
    DrawListPlayer player;
};

} // namespace haylen::ui
