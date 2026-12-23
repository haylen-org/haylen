#pragma once

#include <string>

#include "haylen/core/ContractError.hpp"

namespace haylen::test {

class ContractFailure final {
  public:
    // Runs a call and answers the code of the `core::ContractError` it threw, the detailed one or else the name of its result, or an empty text when it threw none.
    template <typename Call> [[nodiscard]] static std::string codeOf(Call&& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getCode().empty() ? std::string(core::ContractError::getResultName(error.getResult())) : error.getCode();
        }

        return {};
    }
};

} // namespace haylen::test
