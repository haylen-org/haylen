#pragma once

#include <concepts>
#include <exception>
#include <new>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"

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
            if (result != HAYLEN_RESULT_OK) {
                raise(result, "The call \"" + std::string(function) + "\" of the service \"" + std::string(service) + "\"");
            }
        }

        // Fails a call of `function` of `holder` that answered `HAYLEN_RESULT_OK` without an object that the description does not mark as one that may be missing: the object that the call returns, or the one in the field of the struct that it returns.
        static void require(HaylenObject object, std::string_view holder, std::string_view function, std::string_view field = {}) {
            if (object.table == nullptr) {
                const std::string missing = field.empty() ? "the object that it has to return" : "the object \"" + std::string(field) + "\" that its answer has to hold";
                throw ContractError(HAYLEN_RESULT_FAILED, "The call \"" + std::string(function) + "\" of \"" + std::string(holder) + "\" succeeded without " + missing + ". Report it to the author of the plugin that provides it.");
            }
        }

        // Fails a call like `require` for an object whose table leaves out a function that its interface requires. The object came to the caller, which never receives it, so it goes back to the plugin through its `release` where it has one.
        template <typename Client> static void requireWhole(HaylenObject object, std::string_view holder, std::string_view function, std::string_view field = {}) {
            require(object, holder, function, field);
            const Client returned(object);
            if (const std::string_view missing = returned.findMissing(); !missing.empty()) {
                if constexpr (requires { returned.release(); }) {
                    returned.release();
                }

                refuse(Client::kName, missing, holder, function);
            }
        }

        // Fails a call like `requireWhole` for an object that stays with its provider, which nobody but the provider releases.
        template <typename Client> static void requireWholeBorrowed(HaylenObject object, std::string_view holder, std::string_view function, std::string_view field = {}) {
            require(object, holder, function, field);
            if (const std::string_view missing = Client(object).findMissing(); !missing.empty()) {
                refuse(Client::kName, missing, holder, function);
            }
        }

        // Throws the failure of a call with its sentence, or with one that starts with the subject for a callee that gave none.
        [[noreturn]] void raise(HaylenResult result, const std::string& subject) const {
            if (kept == HAYLEN_RESULT_OK && !message.empty()) {
                throw ContractError(result, message, code);
            }
            const std::string failed = subject + " failed with \"" + std::string(ContractError::getResultName(result)) + "\"";
            throw ContractError(result, failed + (kept == HAYLEN_RESULT_OK ? " and gave no reason." : ", and its reason did not fit in memory."));
        }

      private:
        [[noreturn]] static void refuse(std::string_view interfaceName, std::string_view missing, std::string_view holder, std::string_view function) {
            throw ContractError(HAYLEN_RESULT_FAILED, "The call \"" + std::string(function) + "\" of \"" + std::string(holder) + "\" returned an object that is not whole. Its table needs " + std::string(missing) + " of \"" + std::string(interfaceName) + "\". Report it to the author of the plugin that provides it.");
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
        } catch (const std::bad_alloc&) {
            ContractError::write(error, ExceptionText::kNoMemory, {});
            return HAYLEN_RESULT_OUT_OF_MEMORY;
        } catch (const std::exception& failure) {
            ContractError::write(error, failure.what(), {});
            return HAYLEN_RESULT_FAILED;
        } catch (...) {
            ContractError::write(error, kUnknownFailure, {});
            return HAYLEN_RESULT_FAILED;
        }
    }

    // Runs the body of a function with errors once its call passed the checks of the contract, whose failure becomes the result of the call. A registry that refuses an entry of a plugin that gave no error writes the sentence to the reporter, since the plugin would go on without what it added and nobody would learn why.
    template <std::invocable Body> static HaylenResult run(HaylenError* error, const ContractChecks::Call& checked, Body&& body) noexcept {
        if (error == nullptr && checked.function == kRegistration) {
            Collector refusal;
            const HaylenResult result = run(refusal.getError(), checked, std::forward<Body>(body));
            if (result != HAYLEN_RESULT_OK) {
                ContractChecks::report([&] { return "The service \"" + std::string(checked.service) + "\" refused what a plugin added, and the plugin did not read the reason. " + refusal.getMessage(); });
            }

            return result;
        }

        if (const HaylenResult refused = ContractChecks::refuse(error, checked); refused != HAYLEN_RESULT_OK) {
            return refused;
        }

        return run(error, std::forward<Body>(body));
    }

    // Runs the body of a function with errors whose call hands callbacks or objects over, which `release` releases unless the body lets them through with `pass` of the handover that it receives.
    template <std::invocable Release, std::invocable<ContractArguments::Handover<Release>&> Body> static HaylenResult run(HaylenError* error, Release release, Body&& body) noexcept {
        ContractArguments::Handover<Release> handed(std::move(release));
        return run(error, [&] { body(handed); });
    }

    // Runs the body of such a function once its call passed the checks of the contract, and releases what a call that failed them hands over.
    template <std::invocable Release, std::invocable<ContractArguments::Handover<Release>&> Body> static HaylenResult run(HaylenError* error, const ContractChecks::Call& checked, Release release, Body&& body) noexcept {
        ContractArguments::Handover<Release> handed(std::move(release));
        return run(error, checked, [&] { body(handed); });
    }

    // Runs the body of a function that the description declares without errors, whose implementation cannot throw.
    template <std::invocable Body> static std::invoke_result_t<Body> call(Body&& body) noexcept {
        static_assert(std::is_nothrow_invocable_v<Body>, "A function without errors calls only what cannot throw.");
        return body();
    }

    // Runs the body of a function without errors once its call passed the checks of the contract, and answers the empty value of its result for a call that failed them.
    template <std::invocable Body> static std::invoke_result_t<Body> call(const ContractChecks::Call& checked, Body&& body) noexcept {
        if (!ContractChecks::admit(checked)) {
            return std::invoke_result_t<Body>();
        }

        return call(std::forward<Body>(body));
    }

    // Runs the body of a function without errors whose call hands callbacks or objects over, which `release` releases unless the body lets them through.
    template <std::invocable Release, std::invocable<ContractArguments::Handover<Release>&> Body> static std::invoke_result_t<Body, ContractArguments::Handover<Release>&> call(Release release, Body&& body) noexcept {
        static_assert(std::is_nothrow_invocable_v<Body, ContractArguments::Handover<Release>&>, "A function without errors calls only what cannot throw.");
        ContractArguments::Handover<Release> handed(std::move(release));
        return body(handed);
    }

    // Runs the body of such a function once its call passed the checks of the contract, and releases what a call that failed them hands over.
    template <std::invocable Release, std::invocable<ContractArguments::Handover<Release>&> Body> static std::invoke_result_t<Body, ContractArguments::Handover<Release>&> call(const ContractChecks::Call& checked, Release release, Body&& body) noexcept {
        static_assert(std::is_nothrow_invocable_v<Body, ContractArguments::Handover<Release>&>, "A function without errors calls only what cannot throw.");
        ContractArguments::Handover<Release> handed(std::move(release));
        return call(checked, [&]() noexcept { return body(handed); });
    }

  private:
    // The function that adds an entry to a registry, by the grammar of the names of the contract.
    static constexpr std::string_view kRegistration = "add";
    static constexpr std::string_view kUnknownFailure = "It failed with a value that is not a C++ exception.";
};

} // namespace haylen::core
