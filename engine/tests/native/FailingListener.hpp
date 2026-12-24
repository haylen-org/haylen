#pragma once

#include "haylen/contract/HaylenContract.h"

namespace native_test_plugin {

// A listener of events that throws, which the test library makes through the C++ layer of the contract, as the engine part of a plugin that ships as a library does.
class FailingListener final {
  public:
    [[nodiscard]] static HaylenCallback make();
};

} // namespace native_test_plugin
