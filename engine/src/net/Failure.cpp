#include "haylen/net/Failure.hpp"

namespace haylen::net {

core::ContractError Failure::makeError(Code code, const std::string& message) {
    return {HAYLEN_RESULT_FAILED, message, std::string(core::EnumNames<Code>::name(code))};
}

bool Failure::hasCode(const core::ContractError& error, Code code) {
    return error.getCode() == core::EnumNames<Code>::name(code);
}

} // namespace haylen::net
