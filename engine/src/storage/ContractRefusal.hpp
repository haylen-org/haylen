#pragma once

#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::storage {

// Runs the work of a function of the contract whose argument the storage refuses with `std::invalid_argument`, such as a key or JSON text it cannot keep, and answers that refusal with `invalid`.
class ContractRefusal final {
  public:
    ContractRefusal() = delete;

    template <typename Work> static decltype(auto) run(Work&& work) {
        try {
            return std::forward<Work>(work)();
        } catch (const std::invalid_argument& refusal) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, refusal.what());
        }
    }
};

} // namespace haylen::storage
