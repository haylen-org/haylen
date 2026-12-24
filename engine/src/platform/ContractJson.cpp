#include "platform/ContractJson.hpp"

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JsonValidator.hpp"

namespace haylen::platform {

core::Json ContractJson::parse(std::string_view text, std::string_view subject) {
    if (text.empty()) {
        return nullptr;
    }

    try {
        return core::Json::parse(text);
    } catch (const core::Json::exception& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, core::JsonValidator::describe(failure, text, subject));
    }
}

} // namespace haylen::platform
