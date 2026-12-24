#pragma once

#include <concepts>
#include <exception>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>

#include "haylen/core/Failure.hpp"

namespace haylen::core {

// The answer of a call that may fail and that no exception reports, such as one that finishes in a later frame: the value or the failure, never both and never neither. A context whose callers act on more than a code names its own failure in `Error`, such as `assets::LoadError`. Reading the side that a result does not hold is a mistake of the caller and throws `std::logic_error`.
template <typename T, typename Error = Failure> class [[nodiscard]] Result final {
  public:
    Result(T value) : content(std::in_place_index<0>, std::move(value)) {}
    Result(Error failure) : content(std::in_place_index<1>, std::move(failure)) {}

    // Runs the work and answers what it returned or the failure of the exception that it threw. A result whose error is an exception of its own answers that exception, and every other one leaves the call.
    template <typename Work>
    static Result attempt(Work&& work)
        requires std::is_same_v<Error, Failure>
    {
        try {
            T value = std::forward<Work>(work)();
            return value;
        } catch (...) {
            return Failure::from(std::current_exception());
        }
    }
    template <typename Work>
    static Result attempt(Work&& work)
        requires std::derived_from<Error, std::exception>
    {
        try {
            T value = std::forward<Work>(work)();
            return value;
        } catch (const Error& failure) {
            return failure;
        }
    }

    [[nodiscard]] bool isOk() const noexcept {
        return content.index() == 0;
    }

    [[nodiscard]] const T& getValue() const& {
        requireValue();
        return std::get<0>(content);
    }
    [[nodiscard]] T&& getValue() && {
        requireValue();
        return std::get<0>(std::move(content));
    }

    [[nodiscard]] const Error& getFailure() const& {
        requireFailure();
        return std::get<1>(content);
    }
    [[nodiscard]] Error&& getFailure() && {
        requireFailure();
        return std::get<1>(std::move(content));
    }

  private:
    void requireValue() const {
        if (!isOk()) {
            throw std::logic_error("The call failed, so its result holds no value. Check \"isOk\" before \"getValue\", and read why it failed from \"getFailure\".");
        }
    }

    void requireFailure() const {
        if (isOk()) {
            throw std::logic_error("The call worked, so its result holds no failure. Check \"isOk\" before \"getFailure\".");
        }
    }

    std::variant<T, Error> content;
};

// The answer of a call without a value, which a result without a failure is.
template <typename Error> class [[nodiscard]] Result<void, Error> final {
  public:
    Result() = default;
    Result(Error failure) : answer(std::move(failure)) {}

    template <typename Work>
    static Result attempt(Work&& work)
        requires std::is_same_v<Error, Failure>
    {
        try {
            std::forward<Work>(work)();
            return {};
        } catch (...) {
            return Failure::from(std::current_exception());
        }
    }
    template <typename Work>
    static Result attempt(Work&& work)
        requires std::derived_from<Error, std::exception>
    {
        try {
            std::forward<Work>(work)();
            return {};
        } catch (const Error& failure) {
            return failure;
        }
    }

    [[nodiscard]] bool isOk() const noexcept {
        return answer.isOk();
    }

    [[nodiscard]] const Error& getFailure() const& {
        return answer.getFailure();
    }
    [[nodiscard]] Error&& getFailure() && {
        return std::move(answer).getFailure();
    }

  private:
    Result<std::monostate, Error> answer{std::monostate{}};
};

} // namespace haylen::core
