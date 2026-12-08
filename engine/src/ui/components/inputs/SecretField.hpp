#pragma once

#include "haylen/math/Rect.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/components/inputs/TextEntry.hpp"

namespace haylen::ui {

class SecretField final : public TextEntry {
  public:
    static void describe(KindBuilder<SecretField>& builder);

  protected:
    void render(Context& context, const math::Rect& bounds) override;
};

} // namespace haylen::ui
