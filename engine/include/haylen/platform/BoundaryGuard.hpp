#pragma once

#include <array>
#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string_view>
#include <type_traits>
#include <utility>

#include "haylen/core/ExceptionText.hpp"

namespace haylen::platform {

// Runs the body of every entry that code of another language calls, the JNI functions of Android, the methods and blocks that UIKit, AppKit and plugins call on the Apple platforms, the functions that the page calls, the C interface of native libraries and the callbacks that C libraries and systems call, so no C++ exception crosses into a language that cannot carry it and ends the process. A failure becomes an engine error that names the entry, and the caller goes on. An entry that answers a value answers the value that the caller reads as a failure.
class BoundaryGuard final {
  public:
    // The longest name of an entry and reason of a failure that a realtime entry keeps, which longer ones keep the start of.
    static constexpr std::size_t kRealtimeEntrySize = 96;
    static constexpr std::size_t kRealtimeReasonSize = 416;

    BoundaryGuard() = delete;

    template <std::invocable Body> static void run(std::string_view entry, Body&& body) noexcept {
        static_assert(std::is_void_v<std::invoke_result_t<Body>>, "An entry that answers a value names the value of its failure.");
        try {
            std::forward<Body>(body)();
        } catch (const std::exception& error) {
            report(entry, core::ExceptionText::describe(error));
        } catch (...) {
            report(entry, kUnknownFailure);
        }
    }

    template <std::invocable Body, typename Result = std::invoke_result_t<Body>> static Result run(std::string_view entry, std::type_identity_t<Result> failure, Body&& body) noexcept {
        try {
            return std::forward<Body>(body)();
        } catch (const std::exception& error) {
            report(entry, core::ExceptionText::describe(error));
        } catch (...) {
            report(entry, kUnknownFailure);
        }

        return failure;
    }

    // The guard of an entry of a realtime thread, such as the callbacks of the audio device, which neither allocates nor locks: it keeps the first failure in a fixed record, counts the ones that arrive while the record is full, and `reportRealtime` logs them from a thread that may allocate.
    template <std::invocable Body> static void runRealtime(std::string_view entry, Body&& body) noexcept {
        static_assert(std::is_void_v<std::invoke_result_t<Body>>, "An entry that answers a value names the value of its failure.");
        try {
            std::forward<Body>(body)();
        } catch (const std::exception& error) {
            keep(entry, error.what());
        } catch (...) {
            keep(entry, kUnknownFailure);
        }
    }

    template <std::invocable Body, typename Result = std::invoke_result_t<Body>> static Result runRealtime(std::string_view entry, std::type_identity_t<Result> failure, Body&& body) noexcept {
        try {
            return std::forward<Body>(body)();
        } catch (const std::exception& error) {
            keep(entry, error.what());
        } catch (...) {
            keep(entry, kUnknownFailure);
        }

        return failure;
    }

    // Logs the failure that a realtime entry kept and how many more failed meanwhile, and empties the record. The engine calls it at the start of every frame.
    static void reportRealtime();

  private:
    // The record of the failure of a realtime entry. Its state goes from empty to written by the realtime thread that claims it, and to ready once its text is complete.
    struct RealtimeFailure {
        std::atomic<std::uint8_t> state = 0;
        std::array<char, kRealtimeEntrySize> entry{};
        std::size_t entrySize = 0;
        std::array<char, kRealtimeReasonSize> reason{};
        std::size_t reasonSize = 0;
    };

    static constexpr std::uint8_t kEmpty = 0;
    static constexpr std::uint8_t kWriting = 1;
    static constexpr std::uint8_t kReady = 2;
    static constexpr std::string_view kUnknownFailure = "It failed with a value that is not a C++ exception.";

    static RealtimeFailure realtimeFailure;
    static std::atomic<std::uint64_t> droppedFailures;

    static void report(std::string_view entry, std::string_view reason) noexcept;
    static void keep(std::string_view entry, std::string_view reason) noexcept;
};

} // namespace haylen::platform
