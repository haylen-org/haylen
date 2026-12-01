#pragma once

#include <concepts>
#include <exception>
#include <string_view>
#include <type_traits>
#include <utility>

#include "haylen/core/Log.hpp"

namespace haylen::platform {

// Runs the body of every entry that code of another language calls, the JNI functions of Android, the methods and blocks that UIKit, AppKit and plugins call on the Apple platforms, the functions that the page calls and the C interface of native libraries, so no C++ exception crosses into a language that cannot carry it and ends the process. A failure becomes an engine error that names the entry, and the caller goes on. An entry that answers a value answers the value that the caller reads as a failure.
class BoundaryGuard final {
  public:
    BoundaryGuard() = delete;

    template <std::invocable Body> static void run(std::string_view entry, Body&& body) noexcept {
        static_assert(std::is_void_v<std::invoke_result_t<Body>>, "An entry that answers a value names the value of its failure.");
        try {
            std::forward<Body>(body)();
        } catch (const std::exception& error) {
            report(entry, error.what());
        } catch (...) {
            report(entry, kUnknownFailure);
        }
    }

    template <std::invocable Body, typename Result = std::invoke_result_t<Body>> static Result run(std::string_view entry, std::type_identity_t<Result> failure, Body&& body) noexcept {
        try {
            return std::forward<Body>(body)();
        } catch (const std::exception& error) {
            report(entry, error.what());
        } catch (...) {
            report(entry, kUnknownFailure);
        }

        return failure;
    }

  private:
    static constexpr std::string_view kUnknownFailure = "It failed with a value that is not a C++ exception.";

    static void report(std::string_view entry, std::string_view reason) noexcept {
        core::Log::error("Haylen could not finish \"{}\". {}", entry, reason);
    }
};

} // namespace haylen::platform
