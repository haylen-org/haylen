#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/FrameThread.hpp"

namespace haylen::core {

// The checks of the calls that cross the plugin contract into the providers of one binary, which the generated providers run through `ContractGuard` before each call of a function that runs on the frame thread or passes a struct. Every build checks the type of each struct that a call passes, since a provider that read another one would read past its memory, and a development build of the engine turns on the check of the thread. A failed check fails the call with its sentence, and a function that declares no errors does nothing and writes the sentence to the reporter instead.
class ContractChecks final {
  public:
    enum class Thread : std::uint8_t {
        Frame,
        Any,
        Worker,
        Realtime,
    };

    // A struct that a call passes, with the id and the qualified name of the type that the description gives it.
    struct Passed {
        const HaylenStruct* value;
        std::uint64_t type;
        std::string_view name;
    };

    // A call of a function of a service, with the thread that the description gives the function and the structs that the call passes, which live as long as the call.
    struct Call {
        Thread thread;
        std::string_view service;
        std::string_view function;
        std::initializer_list<Passed> passed;
    };

    // Receives the sentence of a failed check of a function without errors.
    using Reporter = void (*)(std::string_view message);

    // Sets what receives the failures of the functions without errors, and returns what received them before.
    static Reporter setReporter(Reporter value) noexcept {
        return reporter.exchange(value);
    }

    // Turns the check of the thread of each call on or off, and returns whether it was on.
    static bool setThreadCheck(bool value) noexcept {
        return checksThread.exchange(value);
    }

    // Returns the result of the first check that fails, with its sentence written into the error of the caller, or `HAYLEN_RESULT_OK`.
    [[nodiscard]] static HaylenResult refuse(HaylenError* error, const Call& call) noexcept {
        const HaylenResult result = find(call);
        if (result == HAYLEN_RESULT_OK) {
            return result;
        }

        try {
            ContractError::write(error, describe(call, result), {});
            return result;
        } catch (...) {
            // A refusal that cannot write its sentence for lack of memory still refuses the call.
            return HAYLEN_RESULT_OUT_OF_MEMORY;
        }
    }

    // Returns whether a call of a function without errors passes its checks, and writes the sentence of the failure to the reporter when it does not.
    [[nodiscard]] static bool admit(const Call& call) noexcept {
        const HaylenResult result = find(call);
        if (result == HAYLEN_RESULT_OK) {
            return true;
        }

        ContractChecks::report([&] { return describe(call, result); });
        return false;
    }

    // Writes the sentence that the function makes to the reporter, for a call of a function without errors that a provider does not run.
    template <typename Describe> static void report(Describe&& describe) noexcept {
        const Reporter receive = reporter.load();
        if (receive == nullptr) {
            return;
        }

        try {
            receive(std::forward<Describe>(describe)());
        } catch (...) {
            // A sentence that does not fit in memory still leaves the reporter told of the refusal.
            receive("A call of the plugin contract was refused, and its reason did not fit in memory.");
        }
    }

  private:
    [[nodiscard]] static bool isOther(const Passed& entry) noexcept {
        return entry.value == nullptr || entry.value->type != entry.type;
    }

    // Returns the result of the first check that fails, and allocates nothing, since every call runs it.
    [[nodiscard]] static HaylenResult find(const Call& call) noexcept {
        if (call.thread == Thread::Frame && checksThread.load(std::memory_order_relaxed) && !FrameThread::isCurrent()) {
            return HAYLEN_RESULT_WRONG_THREAD;
        }

        return std::ranges::any_of(call.passed, &ContractChecks::isOther) ? HAYLEN_RESULT_INVALID : HAYLEN_RESULT_OK;
    }

    [[nodiscard]] static std::string describe(const Call& call, HaylenResult result) {
        if (result == HAYLEN_RESULT_WRONG_THREAD) {
            return std::format("The function \"{}\" of the service \"{}\" runs on the frame thread, and a plugin called it from another thread.", call.function, call.service);
        }

        const Passed* const other = std::ranges::find_if(call.passed, &ContractChecks::isOther);
        return std::format("The function \"{}\" of the service \"{}\" takes the struct \"{}\", and a plugin passed another one.", call.function, call.service, other->name);
    }

    inline static std::atomic<bool> checksThread{false};
    inline static std::atomic<Reporter> reporter{nullptr};
};

} // namespace haylen::core
