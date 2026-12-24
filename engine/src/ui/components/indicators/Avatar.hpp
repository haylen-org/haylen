#pragma once

#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A round picture of a player, or the initials of a name when there is no picture.
class Avatar final : public Component {
  public:
    static void describe(KindBuilder<Avatar>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    // The share of the circle that the initials take across at most.
    static constexpr float kInitialsShare = 0.8F;

    // Takes the first letter of the first two words.
    [[nodiscard]] static std::string getInitials(std::string_view fullName);

    std::string image;
    TextValue name;
    float size = 64.0F;
};

} // namespace haylen::ui
