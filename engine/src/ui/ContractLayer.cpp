#include "ui/ContractLayer.hpp"

#include <cstdint>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ContractPainter.hpp"

namespace haylen::ui {

bool ContractLayer::hitTest(math::Vec2 point) const {
    return client.hitTest(point);
}

// The contract names the devices of pointers and the navigation actions in the order of the UI, so each one keeps its value.
bool ContractLayer::handlePointer(const PointerEvent& event) {
    const LayerClient::Pointer pointer{
        .phase = toPhase(event.kind),
        .id = event.id,
        .device = static_cast<LayerClient::PointerDevice>(event.device),
        .position = event.position,
        .scroll = event.scroll,
    };
    return client.handlePointer(pointer);
}

bool ContractLayer::handleKey(const KeyEvent& event) {
    const LayerClient::Key key{
        .key = core::EnumNames<input::Key>::name(event.key),
        .down = event.down,
        .repeat = event.repeat,
        .modifiers = toModifiers(event.modifiers),
        .cancelled = event.cancelled,
    };
    return client.handleKey(key);
}

bool ContractLayer::handleAction(const ActionEvent& event) {
    return client.handleAction({.action = static_cast<LayerClient::NavigationAction>(event.action), .down = event.down, .cancelled = event.cancelled});
}

// The plugin paints into the list of the layer, which replays in units of the UI over the whole display.
void ContractLayer::draw(const DrawContext& drawing) {
    list.clear();
    Painter painter(list);
    {
        ContractPainter target(painter, context);
        client.draw(target.getClient());
    }

    drawing.renderer.beginWorld(drawing.camera);
    player.play(drawing.renderer, {.list = &list}, context.getBackend().getDisplayRect());
}

bool ContractLayer::isAnimating() const {
    return client.isAnimating();
}

LayerClient::PointerPhase ContractLayer::toPhase(PointerEvent::Kind kind) noexcept {
    switch (kind) {
    case PointerEvent::Kind::Down:
        return LayerClient::PointerPhase::Down;
    case PointerEvent::Kind::Move:
        return LayerClient::PointerPhase::Move;
    case PointerEvent::Kind::Up:
        return LayerClient::PointerPhase::Up;
    case PointerEvent::Kind::Cancel:
        return LayerClient::PointerPhase::Cancel;
    case PointerEvent::Kind::Wheel:
        return LayerClient::PointerPhase::Wheel;
    case PointerEvent::Kind::Enter:
        return LayerClient::PointerPhase::Enter;
    case PointerEvent::Kind::Leave:
        return LayerClient::PointerPhase::Leave;
    }

    return LayerClient::PointerPhase::Move;
}

std::uint32_t ContractLayer::toModifiers(const input::KeyModifiers& modifiers) noexcept {
    const auto bit = [](bool held, LayerClient::Modifier modifier) { return held ? 1U << static_cast<std::uint32_t>(modifier) : 0U; };
    return bit(modifiers.shift, LayerClient::Modifier::Shift) | bit(modifiers.control, LayerClient::Modifier::Control) | bit(modifiers.alt, LayerClient::Modifier::Alt) | bit(modifiers.super, LayerClient::Modifier::Super);
}

} // namespace haylen::ui
