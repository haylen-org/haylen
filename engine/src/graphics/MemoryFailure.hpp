#pragma once

#include <exception>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Failure.hpp"

namespace haylen::graphics {

// Tells the failures of a moment without memory, which may pass, from those of what was asked, which stay.
class MemoryFailure final {
  public:
    MemoryFailure() = delete;

    // Whether the processor or the GPU had no memory left for the work, where the graphics API tells it.
    [[nodiscard]] static bool matches(const std::exception_ptr& failure) {
        return core::Failure::from(failure).code == core::ContractError::getResultName(HAYLEN_RESULT_OUT_OF_MEMORY);
    }
};

} // namespace haylen::graphics
