#include "haylen/storage/StoredJson.hpp"

#include <stdexcept>

#include "haylen/core/JsonValidator.hpp"

namespace haylen::storage {

core::Json StoredJson::parse(std::string_view text, std::string_view subject) {
    try {
        return core::Json::parse(text);
    } catch (const core::Json::exception& failure) {
        throw std::invalid_argument(core::JsonValidator::describe(failure, text, subject));
    }
}

} // namespace haylen::storage
