#pragma once

#include <exception>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::platform::web {

// The calls of the page that answer a number, which answer -1 when they fail and keep the error as the JSON `{code, message}` that the page reads and rejects the call with.
class Call final {
  public:
    // A call that failed, with the stable code of the contract of the page, such as `invalidPath`, and the sentence for the person.
    class Error final : public std::runtime_error {
      public:
        Error(std::string errorCode, const std::string& message) : std::runtime_error(message), code(std::move(errorCode)) {}

        [[nodiscard]] const std::string& getCode() const noexcept {
            return code;
        }

      private:
        std::string code;
    };

    // Runs the body of a call and answers its number, or keeps its error in `lastError` and answers -1. An error without a code of the contract takes the code `failed`.
    template <typename Body> [[nodiscard]] static int answer(std::string& lastError, Body&& body) {
        try {
            return body();
        } catch (const Error& error) {
            lastError = describe(error.getCode(), error.what());
            return -1;
        } catch (const std::exception& error) {
            lastError = describe("failed", core::ExceptionText::describe(error));
            return -1;
        }
    }

    [[nodiscard]] static std::string describe(const std::string& code, const std::string& message) {
        return core::Json{{"code", code}, {"message", message}}.dump();
    }
};

} // namespace haylen::platform::web
