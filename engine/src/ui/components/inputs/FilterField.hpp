#pragma once

#include "haylen/math/Rect.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/components/inputs/TextEntry.hpp"

namespace haylen::ui {

// A search field with a magnifier and a button that clears it.
class FilterField final : public TextEntry {
  public:
    static void describe(KindBuilder<FilterField>& builder);

  protected:
    void render(Context& context, const math::Rect& bounds) override;
};

} // namespace haylen::ui
