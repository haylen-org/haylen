#pragma once

#include <utility>

namespace haylen::physics {

// Marks a part of the step of a physics world while it runs, also when that part fails, and leaves the mark of a step around it.
class StepScope final {
  public:
    explicit StepScope(bool& flag) noexcept : running(flag), previous(std::exchange(flag, true)) {}
    ~StepScope() {
        running = previous;
    }

    StepScope(const StepScope&) = delete;
    StepScope& operator=(const StepScope&) = delete;

  private:
    bool& running;
    bool previous;
};

} // namespace haylen::physics
