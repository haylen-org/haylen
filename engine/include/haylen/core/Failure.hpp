#pragma once

#include <exception>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::core {

// Why a call failed: the stable code that code compares, such as `unsupported`, the sentence for the person, and what else the app may act on, which is null for none. Lua receives it as the table `{code, message, data}`.
struct Failure {
    // The code of a failure that has only its sentence, since nothing about it tells it apart from any other.
    static constexpr std::string_view kFailed = "failed";

    // The code of a call that ended without an answer, since the app gave it up or what it worked on went.
    static constexpr std::string_view kCancelled = "cancelled";

    std::string code{kFailed};
    std::string message{};
    Json data{};

    // Reads the failure of an exception with the code that the exception carries, such as the one of a `ContractError` or of a `FailureSource`, `outOfMemory` for a failed allocation and `failed` for every other one.
    [[nodiscard]] static Failure from(const std::exception& error);
    [[nodiscard]] static Failure from(const std::exception_ptr& error);
};

} // namespace haylen::core
