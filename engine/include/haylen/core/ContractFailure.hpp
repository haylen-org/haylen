#pragma once

#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Result.hpp"

namespace haylen::core {

// What the answers of the plugin contract tell of a result: the code and the sentence of its failure, or two empty texts for a value. The texts live as long as the result.
struct ContractFailure {
    std::string_view code{};
    std::string_view message{};

    template <typename T> [[nodiscard]] static ContractFailure of(const Result<T>& result) {
        return result.isOk() ? ContractFailure{} : ContractFailure{.code = result.getFailure().code, .message = result.getFailure().message};
    }

    // Tells whether the answer of a plugin is a failure, which has a code, a sentence or both.
    [[nodiscard]] static bool isGiven(std::string_view code, std::string_view message) noexcept {
        return !code.empty() || !message.empty();
    }

    // The failure that a plugin answers, whose code is `failed` for a plugin that gives only its sentence, and whose sentence names the code for a plugin that gives only that.
    [[nodiscard]] static Failure read(std::string_view code, std::string message) {
        if (message.empty()) {
            message = std::format("A plugin failed with the code \"{}\" and gave no reason.", code);
        }

        return {.code = std::string(code.empty() ? Failure::kFailed : code), .message = std::move(message)};
    }

    // The failure that a plugin answers, whose sentence follows the one that says what the plugin could not do.
    [[nodiscard]] static Failure read(std::string_view code, std::string message, std::string_view refused) {
        Failure failure = read(code, std::move(message));
        failure.message = std::format("{} {}", refused, failure.message);
        return failure;
    }
};

} // namespace haylen::core
