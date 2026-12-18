// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9e828b828eb62f75646378c34ea9187da81739bbfc018594d6ad3a7a76ae7105`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// What the app lacks for a call, such as a feature of the permissions policy of a page.
struct AnswerRequirement {
    std::string_view kind{};
    std::string_view name{};
    std::string_view file{};
    std::string_view snippet{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPlatformAnswerRequirement toC(const AnswerRequirement& value) noexcept {
        HaylenPlatformAnswerRequirement result{};
        result.header.type = HAYLEN_PLATFORM_ANSWER_REQUIREMENT_TYPE;
        result.header.next = value.next;
        result.kind = core::ContractValues::toC(value.kind);
        result.name = core::ContractValues::toC(value.name);
        result.file = core::ContractValues::toC(value.file);
        result.snippet = core::ContractValues::toC(value.snippet);
        return result;
    }
    [[nodiscard]] static AnswerRequirement fromC(const HaylenPlatformAnswerRequirement& value) noexcept {
        AnswerRequirement result;
        result.kind = core::ContractValues::fromC(value.kind);
        result.name = core::ContractValues::fromC(value.name);
        result.file = core::ContractValues::fromC(value.file);
        result.snippet = core::ContractValues::fromC(value.snippet);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::platform
