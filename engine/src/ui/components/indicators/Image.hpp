#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class Image final : public Component {
  public:
    enum class Fit : std::uint8_t {
        Contain,
        Cover,
        Fill,
    };

    static void describe(KindBuilder<Image>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    std::string image;
    Fit fit = Fit::Contain;
    float scale = 1.0F;
    math::Color tint = math::Color::white();
    float radius = 0.0F;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Image::Fit> : EnumTable<haylen::ui::Image::Fit> {
    static constexpr std::array<Entry, 3> kNames{{
        {"contain", Value::Contain},
        {"cover", Value::Cover},
        {"fill", Value::Fill},
    }};
};

} // namespace haylen::core
