// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `8fe99c75dcf6141e38f6a1be3e3a4e626df8b426c5f5711ea168c84b121a5f44`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/AnswerState.hpp"

namespace haylen::platform {

// The answer of a call that the system may refuse, which the engine hands the app as a state of one vocabulary on every platform.
struct Answer {
    AnswerState state{};
    std::span<const HaylenPlatformAnswerRequirement> missing{};
    std::string_view message{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPlatformAnswer toC(const Answer& value) noexcept {
        HaylenPlatformAnswer result{};
        result.header.type = HAYLEN_PLATFORM_ANSWER_TYPE;
        result.header.next = value.next;
        result.state = static_cast<std::uint32_t>(value.state);
        result.missing = value.missing.data();
        result.missingCount = value.missing.size();
        result.message = haylen::core::ContractValues::toC(value.message);
        return result;
    }
    [[nodiscard]] static Answer fromC(const HaylenPlatformAnswer& value) noexcept {
        Answer result;
        result.state = static_cast<AnswerState>(value.state);
        result.missing = value.missingCount == 0 ? std::span<const HaylenPlatformAnswerRequirement>() : std::span<const HaylenPlatformAnswerRequirement>(value.missing, value.missingCount);
        result.message = haylen::core::ContractValues::fromC(value.message);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::platform
