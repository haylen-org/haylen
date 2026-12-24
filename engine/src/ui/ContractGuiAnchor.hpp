#pragma once

#include "haylen/ui/GuiAnchor.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"

namespace haylen::ui {

// An anchor of a plugin, which `haylen.ui.Guis` gives to a GUI and which asks the plugin where the GUI goes. It releases the object of the plugin as it ends.
class ContractGuiAnchor final : public GuiAnchor {
  public:
    explicit ContractGuiAnchor(GuiAnchorClient object) noexcept : client(object) {}
    ~ContractGuiAnchor() override;

    ContractGuiAnchor(const ContractGuiAnchor&) = delete;
    ContractGuiAnchor& operator=(const ContractGuiAnchor&) = delete;

    [[nodiscard]] Spot locate(const Frame& frame) override;

  private:
    GuiAnchorClient client;
};

} // namespace haylen::ui
