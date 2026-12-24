#pragma once

#include <lua.hpp>

#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::lua {

// An error that a binding throws for a failure that apps tell apart by its code. The guard of the bindings raises it in Lua as the one shape of the failures of the Lua API, the table `{code, message, data}`, which `tostring` reads as its message.
class CodedError final : public std::runtime_error, public haylen::core::FailureSource {
  public:
    CodedError(std::string value, const std::string& message, haylen::core::Json details = {}) : std::runtime_error(message), code(std::move(value)), data(std::move(details)) {}

    [[nodiscard]] const std::string& getCode() const noexcept {
        return code;
    }

    [[nodiscard]] const haylen::core::Json& getData() const noexcept {
        return data;
    }

    [[nodiscard]] haylen::core::Failure getFailure() const override {
        return {.code = code, .message = what(), .data = data};
    }

    // Pushes the table of a failure, without `data` while it is null.
    static void push(lua_State* L, std::string_view code, std::string_view message, const haylen::core::Json& data);

  private:
    // The metatable of the failures, whose `__tostring` answers the message.
    static constexpr const char* kType = "haylen.Failure";

    static int toText(lua_State* L);

    std::string code;
    haylen::core::Json data;
};

} // namespace haylen::lua
