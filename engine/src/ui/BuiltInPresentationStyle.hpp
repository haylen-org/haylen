#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "haylen/core/EnumTable.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/PresentationStyle.hpp"

namespace haylen::ui {

// The styles of presentations that the navigation brings: a sheet that rests at its detents along the bottom or floats as a card on a wide screen, a cover of the whole screen, a dialog that draws its own card over the dimmed screen, a drawer from the start edge, and a popover that points at its anchor and becomes a sheet on a compact screen.
class BuiltInPresentationStyle final : public PresentationStyle {
  public:
    enum class Kind : std::uint8_t {
        Sheet,
        FullScreen,
        Dialog,
        Drawer,
        Popover,
    };

    explicit BuiltInPresentationStyle(Kind value) noexcept : kind(value) {}

    [[nodiscard]] Traits getTraits() const override;
    [[nodiscard]] std::string adapt(const Presentation& presentation, const Frame& frame) const override;
    [[nodiscard]] Layout layout(const Presentation& presentation, const Frame& frame) const override;

  private:
    [[nodiscard]] static Layout getSheetLayout(const Presentation& presentation, const Frame& frame);
    [[nodiscard]] static float getCardHeight(const Presentation::Options& options, const Frame& frame);
    [[nodiscard]] static Layout getDrawerLayout(const Presentation& presentation, const Frame& frame);
    [[nodiscard]] static Layout getPopoverLayout(const Presentation& presentation, const Frame& frame);

    Kind kind;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::BuiltInPresentationStyle::Kind> : EnumTable<haylen::ui::BuiltInPresentationStyle::Kind> {
    static constexpr std::array<Entry, 5> kNames{{{"sheet", Value::Sheet}, {"fullScreen", Value::FullScreen}, {"dialog", Value::Dialog}, {"drawer", Value::Drawer}, {"popover", Value::Popover}}};
};

} // namespace haylen::core
