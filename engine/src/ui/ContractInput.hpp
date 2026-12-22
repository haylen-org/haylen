#pragma once

#include <cstdint>

#include "haylen/input/KeyModifiers.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/input/ActionEvent.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::ui {

// Turns the input of the UI into the events of the contract that the layers and the kinds of nodes of plugins hear.
class ContractInput final {
  public:
    [[nodiscard]] static LayerClient::Pointer toPointer(const PointerEvent& event) noexcept;
    [[nodiscard]] static LayerClient::Key toKey(const KeyEvent& event) noexcept;
    [[nodiscard]] static LayerClient::Action toAction(const ActionEvent& event) noexcept;

  private:
    [[nodiscard]] static LayerClient::PointerPhase toPhase(PointerEvent::Kind kind) noexcept;
    [[nodiscard]] static std::uint32_t toModifiers(const input::KeyModifiers& modifiers) noexcept;
};

} // namespace haylen::ui
