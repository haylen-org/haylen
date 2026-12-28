// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `613f3a2c41f71233dff238513f90bdc499126e9e7d01cc31f744f575cf28dc95`.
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
    static constexpr std::uint64_t kType = HAYLEN_PLATFORM_ANSWER_TYPE;
    static constexpr std::string_view kTypeName = "haylen.platform.Answer";

    AnswerState state{};
    std::span<const HaylenPlatformAnswerRequirement> missing{};
    std::string_view message{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPlatformAnswer toC(const Answer& value) noexcept {
        HaylenPlatformAnswer result{};
        result.header.type = kType;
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
