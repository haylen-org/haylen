#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "ui/components/containers/Linear.hpp"

namespace haylen::ui {

// A column on a themed surface, or on glass with the property `glass`, that keeps the pointer from reaching the app behind it and cuts its children at its edges.
class Surfaced : public Linear {
  public:
    Surfaced(Theme::Surface role, Theme::Color fillColor, bool hasBorder) : Linear(false), surface(role), fill(fillColor), bordered(hasBorder) {}

    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override {
        return PointerCoverage::Block;
    }

  protected:
    // Describes the surface and the properties every surfaced column shares, those of a line of children and the glass, which the description of each such kind adds first.
    template <typename Kind> static void describeSurfaced(KindBuilder<Kind>& builder) {
        describeLinear(builder);
        builder.template property<&Surfaced::glass>("glass", {.invalidation = Invalidation::kStyle, .flags = {.inspect = true}});
    }

    [[nodiscard]] math::Insets getPadding(Context& context) const override;
    [[nodiscard]] bool clipsChildren() const noexcept override {
        return true;
    }
    void paint(PaintContext& paintContext, Painter& painter) override;
    void render(Context& context, const math::Rect2D& bounds) override;

    // The box of the surface from its image or its fill, border and corners in the theme, which glass leaves to the glass it paints.
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;

  private:
    Theme::Surface surface;
    Theme::Color fill;
    bool bordered;
    bool glass = false;
};

} // namespace haylen::ui
