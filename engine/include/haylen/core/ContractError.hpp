#pragma once

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"

namespace haylen::core {

// A failure of a call across the plugin contract, which the C++ layer throws on the side of the caller with the result of the call, its sentence and the detailed code that a plugin may add, such as `maps.offline`.
class ContractError final : public std::runtime_error {
  public:
    static constexpr std::array<std::pair<HaylenResult, std::string_view>, 12> kResultNames{{
        {HAYLEN_RESULT_OK, "ok"},
        {HAYLEN_RESULT_INVALID, "invalid"},
        {HAYLEN_RESULT_NOT_FOUND, "notFound"},
        {HAYLEN_RESULT_UNSUPPORTED, "unsupported"},
        {HAYLEN_RESULT_DENIED, "denied"},
        {HAYLEN_RESULT_CANCELLED, "cancelled"},
        {HAYLEN_RESULT_TIMEOUT, "timeout"},
        {HAYLEN_RESULT_STALE, "stale"},
        {HAYLEN_RESULT_WRONG_THREAD, "wrongThread"},
        {HAYLEN_RESULT_OUT_OF_MEMORY, "outOfMemory"},
        {HAYLEN_RESULT_FAILED, "failed"},
        {HAYLEN_RESULT_WAITING, "waiting"},
    }};

    ContractError(HaylenResult value, const std::string& message, std::string detail = {}) : std::runtime_error(message), result(value), code(std::move(detail)) {}

    [[nodiscard]] HaylenResult getResult() const noexcept {
        return result;
    }

    // The detailed code that a plugin added, or an empty text.
    [[nodiscard]] const std::string& getCode() const noexcept {
        return code;
    }

    [[nodiscard]] static std::string_view getResultName(HaylenResult value) noexcept {
        for (const auto& [known, name] : kResultNames) {
            if (known == value) {
                return name;
            }
        }
        return "failed";
    }

    // Writes a failure into the error that a caller passed, which may be null.
    static void write(HaylenError* error, std::string_view message, std::string_view detail) noexcept {
        if (error != nullptr && error->write != nullptr) {
            error->write(error->user, HaylenString{message.data(), message.size()}, HaylenString{detail.data(), detail.size()});
        }
    }

    // Runs a call of a plugin and throws `std::invalid_argument` with its reason when the plugin answers `invalid`, as the parts of the engine report a value they cannot take.
    template <typename Call> static auto asInvalidArgument(Call&& call) {
        try {
            return call();
        } catch (const ContractError& failure) {
            if (failure.getResult() == HAYLEN_RESULT_INVALID) {
                throw std::invalid_argument(failure.what());
            }

            throw;
        }
    }

    // Runs a call of a part of the engine for a plugin and answers `invalid` with the reason of its `std::invalid_argument`.
    template <typename Call> static auto asInvalidResult(Call&& call) {
        try {
            return call();
        } catch (const std::invalid_argument& failure) {
            throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
        }
    }

  private:
    HaylenResult result;
    std::string code;
};

} // namespace haylen::core
