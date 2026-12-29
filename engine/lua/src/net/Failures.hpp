#pragma once

#include <lua.hpp>

#include <exception>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/net/Failure.hpp"

namespace haylen::lua::net {

// Gives every failure of the functions and methods of `haylen.net` its code.
class Failures final {
  public:
    Failures() = delete;

    // Wraps a function that `Binding::native` calls: a failure of the engine keeps its own code, a value that the function cannot take is `invalid`, and any other failure is `failed`. Errors of Lua, such as an argument of another type, and a failed allocation pass through untouched.
    template <auto Callable> static int coded(lua_State* L) {
        try {
            return Callable(L);
        } catch (const std::bad_alloc&) {
            throw;
        } catch (const lua::CodedError&) {
            throw;
        } catch (const haylen::core::ContractError& failure) {
            throw lua::CodedError(getCode(failure), failure.what());
        } catch (const std::logic_error& failure) {
            throw lua::CodedError("invalid", failure.what());
        } catch (const std::exception& failure) {
            throw lua::CodedError("failed", haylen::core::ExceptionText::describe(failure));
        }
    }

    // Pushes the failure that an event tells, the table `{code, message}`.
    static void push(lua_State* L, const haylen::net::Failure& failure) {
        lua::CodedError::push(L, haylen::core::EnumNames<haylen::net::Failure::Code>::name(failure.code), failure.message, {});
    }

    // Pushes the failure of something that ended, or nil for one that has none.
    static void push(lua_State* L, const std::optional<haylen::net::Failure>& failure) {
        if (failure) {
            push(L, *failure);
        } else {
            lua_pushnil(L);
        }
    }

  private:
    // A plugin or the engine may add a code of its own, and the result of the call names the failure otherwise.
    [[nodiscard]] static std::string getCode(const haylen::core::ContractError& failure) {
        return failure.getCode().empty() ? std::string(haylen::core::ContractError::getResultName(failure.getResult())) : failure.getCode();
    }
};

} // namespace haylen::lua::net
