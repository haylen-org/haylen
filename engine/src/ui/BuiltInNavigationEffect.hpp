#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"
#include "haylen/ui/NavigationEffect.hpp"

namespace haylen::ui {

// The effects that the navigation brings: a change at once, a slide across the reading direction, a cross fade and a rise from the bottom of the screen. A rise moves only the screen above, the one that comes or the one that goes back down, while the screen under it fades, and while the system asks for reduced motion a slide and a rise cross fade instead.
class BuiltInNavigationEffect final : public NavigationEffect {
  public:
    enum class Kind : std::uint8_t {
        None,
        Slide,
        Fade,
        Rise,
    };

    explicit BuiltInNavigationEffect(Kind value) noexcept : kind(value) {}

    [[nodiscard]] Transform pose(const Frame& frame) const override;

  private:
    Kind kind;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::BuiltInNavigationEffect::Kind> : EnumTable<haylen::ui::BuiltInNavigationEffect::Kind> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"slide", Value::Slide}, {"fade", Value::Fade}, {"rise", Value::Rise}}};
};

} // namespace haylen::core
