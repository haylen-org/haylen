#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"

namespace haylen::core {

class EngineHolds;

// The tasks that the system runs the app for in the background, such as a refresh that `BGTaskScheduler` of Apple platforms or WorkManager of Android scheduled, which the plugin that scheduled them starts once the system wakes the app for one. Each task holds the engine of the process for the reason `kLaunchReason` until it ends, so an engine starts without a window for it when none runs, and the app hears it start and end. A task ends when the app finishes it, when the system takes its time back, when its seconds pass, which ends it before the system stops the app, or when the owner of the plugin ends. Any thread starts and expires a task and reads the tasks, and the app finishes them on the frame thread.
class BackgroundTasks final {
  public:
    static constexpr std::string_view kLaunchReason = "backgroundTask";
    static constexpr std::size_t kKeptEnds = 64;

    // How a task ended: the app finished its work or failed it, or the time of the task ran out before the app finished it.
    enum class End : std::uint8_t {
        Finished,
        Failed,
        Expired,
    };

    // A task that the system runs: its name, the seconds that the system gives it as its platform tells, and the function that hands the system how the app finished it, which runs on the frame thread with `true` for work that succeeded.
    struct Task {
        std::string name;
        float seconds = 0.0F;
        std::function<void(bool succeeded)> finish;
    };

    // A task that runs, with the seconds that it has left.
    struct Running {
        std::uint64_t id = 0;
        std::string name;
        float seconds = 0.0F;
    };

    explicit BackgroundTasks(EngineHolds& target) noexcept : holds(target) {}
    BackgroundTasks(const BackgroundTasks&) = delete;
    BackgroundTasks& operator=(const BackgroundTasks&) = delete;

    // Starts a task until its owner ends and returns its id. Throws `std::invalid_argument` for a task without a name or a finish, seconds that are not positive and an owner that ended or belongs to nothing.
    std::uint64_t start(Task task, const Lifetime& owner);

    // Ends a task whose time the system took back, which the system ended itself, so the finish of the task does not run. Returns `false` for a task that ended already, since the system may take the time back while the app finishes the task.
    bool expire(std::uint64_t id);

    // Ends a task that the app finished and hands the system how it went. Returns `false` for a task that ended already, whose end the app hears as an event.
    bool finish(std::uint64_t id, bool succeeded);

    // Ends the tasks whose seconds passed, which hand the system a failure, so the app never runs past the time that the system gives it.
    void endOverdue();

    // A number that changes whenever a task starts or ends, which an engine reads without a lock.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision.load(std::memory_order_acquire);
    }

    // Fills the list with the tasks that run, reusing its storage.
    void read(std::vector<Running>& running);

    // How a task ended, for the last `kKeptEnds` tasks that ended, far more than end between two frames.
    [[nodiscard]] std::optional<End> findEnd(std::uint64_t id);

    [[nodiscard]] bool isRunning();

    // Sets the function that runs on the thread of every start and end of a task, which the platform runtime installs to keep the frames of the app running while a task lasts.
    void setChange(std::function<void()> value);

  private:
    struct Entry {
        std::uint64_t id = 0;
        Task task;
        std::chrono::steady_clock::time_point deadline;
        std::unique_ptr<LifetimeSource> hold;
        ScopedConnection ending;
    };

    [[nodiscard]] std::optional<Entry> take(std::uint64_t id);
    void endWithOwner(std::uint64_t id, const Lifetime& owner);
    void ended(std::uint64_t id, End end);
    void changed();

    EngineHolds& holds;
    std::mutex mutex;
    std::vector<Entry> entries;
    std::deque<std::pair<std::uint64_t, End>> ends;
    std::function<void()> change;
    std::uint64_t next = 1;
    std::atomic<std::uint64_t> revision = 0;
};

template <> struct EnumNames<haylen::core::BackgroundTasks::End> : EnumTable<haylen::core::BackgroundTasks::End> {
    static constexpr std::array<Entry, 3> kNames{{{"finished", Value::Finished}, {"failed", Value::Failed}, {"expired", Value::Expired}}};
};

} // namespace haylen::core
