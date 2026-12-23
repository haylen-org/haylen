#pragma once

#include <exception>
#include <utility>
#include <vector>

namespace haylen::core {

// The failures of steps that all have to run, such as the callbacks that a lost GPU device leaves behind, so a step that fails keeps no other from running and whoever asked for them reports every failure.
class FailureList final {
  public:
    // Runs the step and keeps the exception of the standard library that it ends with.
    template <typename Step> void attempt(Step&& step) {
        try {
            std::forward<Step>(step)();
        } catch (const std::exception&) {
            failures.push_back(std::current_exception());
        }
    }

    // Adds what a step that keeps its failure returned, which is null once it ran well.
    void add(std::exception_ptr failure) {
        if (failure) {
            failures.push_back(std::move(failure));
        }
    }

    // Adds what `Signal::emitCollecting` returned.
    void add(const std::vector<std::exception_ptr>& values) {
        failures.insert(failures.end(), values.begin(), values.end());
    }

    // Throws the first failure, whose way out ends at the error screen, after it wrote the later ones to the log, as the error screen does. Does nothing once every step ran well.
    void raise();

    [[nodiscard]] std::vector<std::exception_ptr> take() noexcept {
        return std::exchange(failures, {});
    }

  private:
    std::vector<std::exception_ptr> failures;
};

} // namespace haylen::core
