#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/components/containers/Linear.hpp"

namespace haylen::ui {

class Row final : public Linear {
  public:
    Row() : Linear(true) {}

    static void describe(KindBuilder<Row>& builder) {
        builder.name("Row");
        describeLinear(builder);
        describeWrapping(builder);
    }
};

} // namespace haylen::ui
