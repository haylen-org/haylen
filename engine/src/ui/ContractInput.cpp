#include "ui/ContractInput.hpp"

#include "haylen/core/EnumNames.hpp"
#include "haylen/input/Key.hpp"
#include "platform/ContractPen.hpp"

namespace haylen::ui {

// The contract names the devices of pointers and the navigation actions in the order of the UI, so each one keeps its value.
LayerClient::Pointer ContractInput::toPointer(const PointerEvent& event) noexcept {
    return {
        .phase = toPhase(event.kind),
        .id = event.id,
        .device = static_cast<platform::PointerDevice>(event.device),
        .position = event.position,
        .scroll = event.scroll,
        .hovering = event.hovering,
        .pen = platform::ContractPen::write(event.pen),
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

platform::PointerPhase ContractInput::toPhase(PointerEvent::Kind kind) noexcept {
    switch (kind) {
    case PointerEvent::Kind::Down:
        return platform::PointerPhase::Down;
    case PointerEvent::Kind::Move:
        return platform::PointerPhase::Move;
    case PointerEvent::Kind::Up:
        return platform::PointerPhase::Up;
    case PointerEvent::Kind::Cancel:
        return platform::PointerPhase::Cancel;
    case PointerEvent::Kind::Wheel:
        return platform::PointerPhase::Wheel;
    case PointerEvent::Kind::Enter:
        return platform::PointerPhase::Enter;
    case PointerEvent::Kind::Leave:
        return platform::PointerPhase::Leave;
    }

    return platform::PointerPhase::Move;
}

std::uint32_t ContractInput::toModifiers(const input::KeyModifiers& modifiers) noexcept {
    const auto bit = [](bool held, LayerClient::Modifier modifier) { return held ? 1U << static_cast<std::uint32_t>(modifier) : 0U; };
    return bit(modifiers.shift, LayerClient::Modifier::Shift) | bit(modifiers.control, LayerClient::Modifier::Control) | bit(modifiers.alt, LayerClient::Modifier::Alt) | bit(modifiers.super, LayerClient::Modifier::Super);
}

} // namespace haylen::ui
