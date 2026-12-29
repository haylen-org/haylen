#pragma once

#include "haylen/net/Failure.hpp"
#include "varn/runtime/FailureCode.h"

namespace haylen::net {

// Turns the reason of a socket of the event loop into the code that apps compare.
class SocketFailure final {
  public:
    SocketFailure() = delete;

    [[nodiscard]] static Failure::Code toCode(varn::runtime::FailureCode reason) noexcept;
};

} // namespace haylen::net
