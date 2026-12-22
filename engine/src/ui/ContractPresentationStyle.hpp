#pragma once

#include <string>
#include <utility>

#include "haylen/ui/PresentationStyle.hpp"
#include "haylen/ui/PresentationStyleClient.hpp"

namespace haylen::ui {

// A style of presentations that a plugin of any language gives through `haylen.ui.PresentationStyle`, whose traits the service read as it added the style, and which the navigation asks as it asks a style of C++.
class ContractPresentationStyle final : public PresentationStyle {
  public:
    ContractPresentationStyle(PresentationStyleClient client, Traits value) noexcept : style(client), traits(std::move(value)) {}

    [[nodiscard]] Traits getTraits() const override {
        return traits;
    }
    [[nodiscard]] std::string adapt(const Presentation& presentation, const Frame& frame) const override;
    [[nodiscard]] Layout layout(const Presentation& presentation, const Frame& frame) const override;

    // Reads the traits that a style of the contract describes, with the transition of the engine for what it leaves empty.
    [[nodiscard]] static Traits toTraits(const PresentationStyleClient::Traits& described);

  private:
    [[nodiscard]] static PresentationStyleClient::Frame toFrame(const Presentation& presentation, const Frame& frame);

    PresentationStyleClient style;
    Traits traits;
};

} // namespace haylen::ui
