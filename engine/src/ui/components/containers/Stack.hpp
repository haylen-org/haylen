#pragma once

#include <cstddef>
#include <optional>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"

namespace haylen::ui {

// Draws its children on top of each other, the later ones above, each placed by its own alignment.
class Stack final : public Component {
  public:
    static void describe(KindBuilder<Stack>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(Context& context, float availableWidth) override;
    void render(Context& context, const math::Rect& bounds) override;

  private:
    math::Insets padding;
    std::optional<Alignment> alignItems;
};

} // namespace haylen::ui
