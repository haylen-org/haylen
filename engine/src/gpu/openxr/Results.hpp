#pragma once

#include <openxr/openxr.h>

#include <string_view>

namespace haylen::gpu::openxr {

// The results of the calls of OpenXR, which the bindings and the runtime of the system check alike.
class Results final {
  public:
    // Throws `std::runtime_error` for a result that failed, with a sentence that says what the runtime could not do, such as `start a session`, and the number of its error.
    static void check(XrResult result, std::string_view action);
};

} // namespace haylen::gpu::openxr
