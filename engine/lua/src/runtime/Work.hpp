#pragma once

namespace haylen::lua {

// Work that Lua started and may end before it finishes, such as a task of `haylen.spawn` or a job of `jobs.spawn`, which the class `haylen.Task` hands to the app.
class Work {
  public:
    virtual ~Work() = default;

    // Ends the work for good, so its code never runs again, and rejects its promise with the code `cancelled`. Work that already ended stays as it is.
    virtual void cancel() = 0;
    [[nodiscard]] virtual bool isActive() const noexcept = 0;
};

} // namespace haylen::lua
