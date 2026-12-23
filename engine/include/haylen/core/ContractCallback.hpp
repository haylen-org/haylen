#pragma once

#include <concepts>
#include <exception>
#include <functional>
#include <memory>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// Holds a callback that crosses the plugin contract and releases it exactly once, when the holder lets it go or `release` ends it first, which the holders of the engine do on the frame thread. The C++ layer makes the callbacks that it hands over with `make`. A failure of a callback reaches the code that invoked it: as the exception it threw when both live in one binary, and as a `ContractError` with its sentence otherwise.
class ContractCallback final {
  public:
    ContractCallback() = default;
    explicit ContractCallback(HaylenCallback value) noexcept : callback(value) {}
    ~ContractCallback() {
        release();
    }

    ContractCallback(const ContractCallback&) = delete;
    ContractCallback& operator=(const ContractCallback&) = delete;
    ContractCallback(ContractCallback&& other) noexcept : callback(std::exchange(other.callback, {})) {}
    ContractCallback& operator=(ContractCallback&& other) noexcept {
        if (this != &other) {
            release();
            callback = std::exchange(other.callback, {});
        }
        return *this;
    }

    // Whether the callback can still be invoked, which it cannot once it was released or when it was never given.
    [[nodiscard]] bool isPresent() const noexcept {
        return callback.invoke != nullptr;
    }

    // Calls the callback with its arguments, and throws its failure.
    void invoke(const HaylenStruct& arguments) const {
        Failure failure;
        failure.check(callback.invoke(callback.user, &arguments, failure.getError()));
    }

    void release() noexcept {
        const HaylenCallback released = std::exchange(callback, {});
        if (released.release != nullptr) {
            released.release(released.user);
        }
    }

    // Makes a callback of the contract from a function that receives the arguments as a struct of the C++ layer, such as `EventsClient::Delivery`, which frees the function once the receiver releases it.
    template <typename Arguments> [[nodiscard]] static HaylenCallback make(std::function<void(const Arguments&)> function) {
        auto box = std::make_unique<std::function<void(const Arguments&)>>(std::move(function));
        return {.invoke = &ContractCallback::invokeEntry<Arguments>, .user = box.release(), .release = &ContractCallback::releaseEntry<Arguments>};
    }

    // Runs the body of a callback that a class writes by hand, whose failure becomes the result of the call.
    template <std::invocable Body> static HaylenResult run(HaylenError* error, Body&& body) noexcept {
        try {
            body();
            return HAYLEN_RESULT_OK;
        } catch (...) {
            if (Failure* const caller = Failure::find(error)) {
                caller->keep(std::current_exception());
                return HAYLEN_RESULT_FAILED;
            }

            return ContractGuard::run(error, [] { throw; });
        }
    }

  private:
    // Hears the failure of one call of a callback. Every binary holds a `write` of its own, so a callback that finds the `write` of its own binary in the error was called by that binary, and hands over its exception as it is.
    class Failure final {
      public:
        Failure() = default;
        Failure(const Failure&) = delete;
        Failure& operator=(const Failure&) = delete;

        [[nodiscard]] static Failure* find(HaylenError* error) noexcept {
            return error != nullptr && error->write == &Failure::write ? static_cast<Failure*>(error->user) : nullptr;
        }

        [[nodiscard]] HaylenError* getError() noexcept {
            return &error;
        }

        void keep(std::exception_ptr value) noexcept {
            exception = std::move(value);
        }

        void check(HaylenResult result) const {
            if (exception) {
                std::rethrow_exception(exception);
            }

            if (result != HAYLEN_RESULT_OK) {
                sentence.raise(result, "A callback of a plugin");
            }
        }

      private:
        static void write(void* user, HaylenString message, HaylenString code) noexcept {
            // clang-format off
            ContractGuard::call([&]() noexcept {
                HaylenError* const collected = static_cast<Failure*>(user)->sentence.getError();
                collected->write(collected->user, message, code);
            });
            // clang-format on
        }

        std::exception_ptr exception;
        ContractGuard::Collector sentence;
        HaylenError error{.user = this, .write = &Failure::write};
    };

    template <typename Arguments> using CForm = decltype(Arguments::toC(std::declval<const Arguments&>()));

    // The header is the first member of every struct of the contract, so the pointer to the header is the pointer to the struct.
    template <typename Arguments> static HaylenResult invokeEntry(void* user, const HaylenStruct* arguments, HaylenError* error) noexcept {
        // clang-format off
        return ContractCallback::run(error, [user, arguments] {
            const auto& function = *static_cast<const std::function<void(const Arguments&)>*>(user);
            function(Arguments::fromC(*reinterpret_cast<const CForm<Arguments>*>(arguments)));
        });
        // clang-format on
    }

    template <typename Arguments> static void releaseEntry(void* user) noexcept {
        const std::unique_ptr<std::function<void(const Arguments&)>> released(static_cast<std::function<void(const Arguments&)>*>(user));
    }

    HaylenCallback callback{};
};

} // namespace haylen::core
