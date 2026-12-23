#pragma once

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"

namespace haylen::nodes3d {

// An operation without a configuration that writes its outputs from its inputs alone.
class BehaviorFunction3D final : public BehaviorOperation3D {
  public:
    using Function = void (*)(BehaviorCall3D& call);

    explicit BehaviorFunction3D(Function value) noexcept : function(value) {}

    void evaluate(BehaviorCall3D& call) const override {
        function(call);
    }

  private:
    Function function;
};

} // namespace haylen::nodes3d
