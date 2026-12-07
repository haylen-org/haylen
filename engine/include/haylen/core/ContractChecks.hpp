#pragma once

#include <atomic>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <string>
#include <string_view>
#include <thread>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// The development checks of the calls that cross the plugin contract into the providers of one binary, which the generated providers run through `ContractGuard` before each call of a function that runs on the frame thread or passes a struct: the thread of the call, the type of every struct it passes and the structs chained to them that the writer marks required, which no provider of the description reads yet. A development build of the engine turns them on. A failed check fails the call with its sentence, and a function that declares no errors does nothing and writes the sentence to the reporter instead.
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

    // Turns the checks on with what receives the failures of the functions without errors.
    static void enable(Reporter value) noexcept {
        reporter.store(value);
        enabled.store(true);
    }

    static void disable() noexcept {
        enabled.store(false);
    }

    [[nodiscard]] static bool isEnabled() noexcept {
        return enabled.load();
    }

    // Names the thread of the frames, which the checks of the functions of the frame thread compare with, from the engine that the thread makes.
    static void setFrameThread(std::thread::id value) noexcept {
        frameThread.store(value);
    }

    // Returns the result of the first check that fails, with its sentence written into the error of the caller, or `HAYLEN_RESULT_OK`.
    [[nodiscard]] static HaylenResult refuse(HaylenError* error, const Call& call) noexcept {
        if (!enabled.load()) {
            return HAYLEN_RESULT_OK;
        }

        try {
            std::string message;
            const HaylenResult result = find(call, message);
            ContractError::write(result == HAYLEN_RESULT_OK ? nullptr : error, message, {});
            return result;
        } catch (...) {
            // A check that cannot write its sentence for lack of memory still refuses the call.
            return HAYLEN_RESULT_OUT_OF_MEMORY;
        }
    }

    // Returns whether a call of a function without errors passes its checks, and writes the sentence of the failure to the reporter when it does not.
    [[nodiscard]] static bool admit(const Call& call) noexcept {
        if (!enabled.load()) {
            return true;
        }

        try {
            std::string message;
            if (find(call, message) == HAYLEN_RESULT_OK) {
                return true;
            }

            if (const Reporter report = reporter.load(); report != nullptr) {
                report(message);
            }
        } catch (...) {
            // A check that cannot write its sentence for lack of memory still refuses the call.
            return false;
        }

        return false;
    }

  private:
    [[nodiscard]] static HaylenResult find(const Call& call, std::string& message) {
        const std::thread::id frame = frameThread.load();
        if (call.thread == Thread::Frame && frame != std::thread::id() && frame != std::this_thread::get_id()) {
            message = std::format("The function \"{}\" of the service \"{}\" runs on the frame thread, and a plugin called it from another thread.", call.function, call.service);
            return HAYLEN_RESULT_WRONG_THREAD;
        }

        for (const Passed& entry : call.passed) {
            if (entry.value == nullptr || entry.value->type != entry.type) {
                message = std::format("The function \"{}\" of the service \"{}\" takes the struct \"{}\", and a plugin passed another one.", call.function, call.service, entry.name);
                return HAYLEN_RESULT_INVALID;
            }

            for (const HaylenStruct* chained = entry.value->next; chained != nullptr; chained = chained->next) {
                if ((chained->flags & HAYLEN_STRUCT_REQUIRED) != 0) {
                    message = std::format("The function \"{}\" of the service \"{}\" received a struct of the type {:#018x} chained to \"{}\" and marked as required, which the service does not read.", call.function, call.service, chained->type, entry.name);
                    return HAYLEN_RESULT_UNSUPPORTED;
                }
            }
        }

        return HAYLEN_RESULT_OK;
    }

    inline static std::atomic<bool> enabled{false};
    inline static std::atomic<Reporter> reporter{nullptr};
    inline static std::atomic<std::thread::id> frameThread{};
};

} // namespace haylen::core
