#pragma once

#include <stdexcept>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics {

// Runs the calls of plugins on the worlds and the bodies of both dimensions.
class WorldCalls final {
  public:
    // Runs a call and answers `invalid` with the sentence of its failure, for a value that the world refuses and for a call that does not suit what it names, such as a force on a static body.
    template <typename Call> static auto run(Call&& call) {
        try {
            return call();
        } catch (const std::logic_error& failure) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
        }
    }
};

} // namespace haylen::physics
