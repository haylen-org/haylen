#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/components/containers/Linear.hpp"

namespace haylen::ui {

class Column final : public Linear {
  public:
    Column() : Linear(false) {}

    static void describe(KindBuilder<Column>& builder) {
        builder.name("Column");
        describeLinear(builder);
        describeWrapping(builder);
    }
};

} // namespace haylen::ui
