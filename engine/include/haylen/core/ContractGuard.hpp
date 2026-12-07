#pragma once

#include <concepts>
#include <exception>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// The guard of the functions that the C++ layer puts into the tables of the plugin contract, which C and every other language call, so no C++ exception crosses the boundary: a failure becomes the result of the call with its sentence written into the error of the caller, which the caller throws again as a `ContractError`.
class ContractGuard final {
  public:
    // Collects on the side of the caller what the callee writes into the error of a call, which allocates only when the call fails.
    class Collector final {
      public:
        Collector() = default;
        Collector(const Collector&) = delete;
        Collector& operator=(const Collector&) = delete;

        [[nodiscard]] HaylenError* getError() noexcept {
            return &error;
        }

        // The sentence that the callee wrote, or an empty text when it gave none.
        [[nodiscard]] const std::string& getMessage() const noexcept {
            return message;
        }

        [[nodiscard]] const std::string& getCode() const noexcept {
            return code;
        }

        // Throws the failure of a call of `function` of `service` that did not answer `HAYLEN_RESULT_OK`.
        void check(HaylenResult result, std::string_view service, std::string_view function) const {
            if (result == HAYLEN_RESULT_OK) {
                return;
            }
            if (kept != HAYLEN_RESULT_OK) {
                throw ContractError(result, describe(result, service, function) + ", and its reason did not fit in memory.");
            }
            if (message.empty()) {
                throw ContractError(result, describe(result, service, function) + " and gave no reason.");
            }
            throw ContractError(result, message, code);
        }

      private:
        [[nodiscard]] static std::string describe(HaylenResult result, std::string_view service, std::string_view function) {
            const std::string name(ContractError::getResultName(result));
            return "The call \"" + std::string(function) + "\" of the service \"" + std::string(service) + "\" failed with \"" + name + "\"";
        }

        static void write(void* user, HaylenString text, HaylenString detail) noexcept {
            ContractGuard::call([&]() noexcept { static_cast<Collector*>(user)->keep(text, detail); });
        }

        void keep(HaylenString text, HaylenString detail) noexcept {
            // Writing the reason allocates, so a lack of memory keeps the result and says that the reason was lost.
            // clang-format off
            kept = ContractGuard::run(nullptr, [&] {
                message.assign(text.data, text.size);
                code.assign(detail.data, detail.size);
            });
            // clang-format on
        }

        HaylenResult kept = HAYLEN_RESULT_OK;
        std::string message;
        std::string code;
        HaylenError error{.user = this, .write = &Collector::write};
    };

    template <std::invocable Body> static HaylenResult run(HaylenError* error, Body&& body) noexcept {
        try {
            body();
            return HAYLEN_RESULT_OK;
        } catch (const ContractError& failure) {
            ContractError::write(error, failure.what(), failure.getCode());
            return failure.getResult();
        } catch (const std::exception& failure) {
            ContractError::write(error, failure.what(), {});
            return HAYLEN_RESULT_FAILED;
        } catch (...) {
            ContractError::write(error, kUnknownFailure, {});
            return HAYLEN_RESULT_FAILED;
        }
    }

    // Runs the body of a function with errors once its call passed the development checks, whose failure becomes the result of the call.
    template <std::invocable Body> static HaylenResult run(HaylenError* error, const ContractChecks::Call& checked, Body&& body) noexcept {
        if (const HaylenResult refused = ContractChecks::refuse(error, checked); refused != HAYLEN_RESULT_OK) {
            return refused;
        }

        return run(error, std::forward<Body>(body));
    }

    // Runs the body of a function that the description declares without errors, whose implementation cannot throw.
    template <std::invocable Body> static std::invoke_result_t<Body> call(Body&& body) noexcept {
        static_assert(std::is_nothrow_invocable_v<Body>, "A function without errors calls only what cannot throw.");
        return body();
    }

    // Runs the body of a function without errors once its call passed the development checks, and answers the empty value of its result for a call that failed them.
    template <std::invocable Body> static std::invoke_result_t<Body> call(const ContractChecks::Call& checked, Body&& body) noexcept {
        if (!ContractChecks::admit(checked)) {
            return std::invoke_result_t<Body>();
        }

        return call(std::forward<Body>(body));
    }

  private:
    static constexpr std::string_view kUnknownFailure = "It failed with a value that is not a C++ exception.";
};

} // namespace haylen::core
