#pragma once

#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/storage/UnavailableError.hpp"
#include "haylen/storage/WriteError.hpp"

namespace haylen::storage {

// Runs the work of a function of the contract whose argument the storage refuses with `std::invalid_argument`, such as a key or JSON text it cannot keep, and answers that refusal with `invalid`. A file that was not written answers `failed` with the code of its reason, such as `diskFull`, and so does a call that needs the user data that the platform keeps from the app, with `unavailable`.
class ContractRefusal final {
  public:
    ContractRefusal() = delete;

    template <typename Work> static decltype(auto) run(Work&& work) {
        try {
            return std::forward<Work>(work)();
        } catch (const std::invalid_argument& refusal) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, refusal.what());
        } catch (const WriteError& refusal) {
            throw core::ContractError(HAYLEN_RESULT_FAILED, refusal.what(), refusal.getFailure().code);
        } catch (const UnavailableError& refusal) {
            throw core::ContractError(HAYLEN_RESULT_FAILED, refusal.what(), refusal.getFailure().code);
        }
    }
};

} // namespace haylen::storage
