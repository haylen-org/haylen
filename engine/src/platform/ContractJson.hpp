#pragma once

#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::platform {

// The JSON that the calls of the contract carry as text, such as the parameters of a call to a plugin or the data of a message to an embedded app.
class ContractJson final {
  public:
    // An empty text reads as null. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a text that is no JSON, with a sentence that starts with the subject.
    [[nodiscard]] static core::Json parse(std::string_view text, std::string_view subject);
};

} // namespace haylen::platform
