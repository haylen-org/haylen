#include "ui/ContractInput.hpp"

#include "haylen/core/EnumNames.hpp"
#include "haylen/input/Key.hpp"

namespace haylen::ui {

// The contract names the devices of pointers and the navigation actions in the order of the UI, so each one keeps its value.
LayerClient::Pointer ContractInput::toPointer(const PointerEvent& event) noexcept {
    return {
        .phase = toPhase(event.kind),
        .id = event.id,
        .device = static_cast<LayerClient::PointerDevice>(event.device),
        .position = event.position,
        .scroll = event.scroll,
    };
}

LayerClient::Key ContractInput::toKey(const KeyEvent& event) noexcept {
    return {
        .key = core::EnumNames<input::Key>::name(event.key),
        .down = event.down,
        .repeat = event.repeat,
        .modifiers = toModifiers(event.modifiers),
        .cancelled = event.cancelled,
    };
}

LayerClient::Action ContractInput::toAction(const ActionEvent& event) noexcept {
    return {.action = static_cast<LayerClient::NavigationAction>(event.action), .down = event.down, .cancelled = event.cancelled};
}

LayerClient::PointerPhase ContractInput::toPhase(PointerEvent::Kind kind) noexcept {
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

std::uint32_t ContractInput::toModifiers(const input::KeyModifiers& modifiers) noexcept {
    const auto bit = [](bool held, LayerClient::Modifier modifier) { return held ? 1U << static_cast<std::uint32_t>(modifier) : 0U; };
    return bit(modifiers.shift, LayerClient::Modifier::Shift) | bit(modifiers.control, LayerClient::Modifier::Control) | bit(modifiers.alt, LayerClient::Modifier::Alt) | bit(modifiers.super, LayerClient::Modifier::Super);
}

} // namespace haylen::ui
