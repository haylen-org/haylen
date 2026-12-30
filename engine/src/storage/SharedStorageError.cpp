#include "haylen/storage/SharedStorageError.hpp"

#include <string>

namespace haylen::storage {

SharedStorageError::SharedStorageError(const platform::Answer& answer) : std::runtime_error(std::string(answer.message)), missing(core::Json::array()) {
    for (const HaylenPlatformAnswerRequirement& entry : answer.missing) {
        const platform::AnswerRequirement requirement = platform::AnswerRequirement::fromC(entry);
        missing.push_back({{"kind", requirement.kind}, {"name", requirement.name}, {"file", requirement.file}, {"snippet", requirement.snippet}});
    }
}

core::Failure SharedStorageError::getFailure() const {
    return {.code = std::string(kCode), .message = what(), .data = core::Json{{"missing", missing}}};
}

} // namespace haylen::storage
