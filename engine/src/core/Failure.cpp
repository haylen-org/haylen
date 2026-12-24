#include "haylen/core/Failure.hpp"

#include <new>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FailureSource.hpp"

namespace haylen::core {

Failure Failure::from(const std::exception& error) {
    if (const auto* source = dynamic_cast<const FailureSource*>(&error)) {
        return source->getFailure();
    }

    if (const auto* refused = dynamic_cast<const ContractError*>(&error)) {
        return {.code = refused->getCode().empty() ? std::string(ContractError::getResultName(refused->getResult())) : refused->getCode(), .message = refused->what()};
    }

    const bool memory = dynamic_cast<const std::bad_alloc*>(&error) != nullptr;
    return {.code = std::string(memory ? ContractError::getResultName(HAYLEN_RESULT_OUT_OF_MEMORY) : kFailed), .message = ExceptionText::describe(error)};
}

Failure Failure::from(const std::exception_ptr& error) {
    try {
        std::rethrow_exception(error);
    } catch (const std::exception& known) {
        return from(known);
    } catch (...) {
        return {.message = "A job failed with an unknown exception."};
    }
}

} // namespace haylen::core
