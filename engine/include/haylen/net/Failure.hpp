#pragma once

#include <string>
#include <string_view>

#include "haylen/core/ContractError.hpp"
#include "haylen/net/FailureCode.hpp"

namespace haylen::net {

// Why a call, a connection or a session of the network failed: the code that apps compare and the sentence for people.
struct Failure {
    using Code = FailureCode;

    Code code = Code::Failed;
    std::string_view message{};

    // The error that a call throws, which carries the name of the code, across the plugin contract too.
    [[nodiscard]] static core::ContractError makeError(Code code, const std::string& message);

    // Reads the name of a code that the platform reports, where a name that Haylen does not know counts as `Failed`.
    [[nodiscard]] static Code readCode(std::string_view name) noexcept;

    [[nodiscard]] static bool hasCode(const core::ContractError& error, Code code);
};

} // namespace haylen::net
