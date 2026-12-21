#include "haylen/core/BackgroundTasks.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::core {

// The hold of a task ends with the task, and the engine holds outside the lock, since the hold may start an engine that reads the tasks.
std::uint64_t BackgroundTasks::start(Task task, Lifetime owner) {
    if (task.name.empty()) {
        throw std::invalid_argument("A background task needs the name that the system knows it by, such as \"refresh\".");
    }

    if (!std::isfinite(task.seconds) || task.seconds <= 0.0F) {
        throw std::invalid_argument(std::format("The background task \"{}\" needs the positive number of seconds that the system gives it.", task.name));
    }

    if (!task.finish) {
        throw std::invalid_argument(std::format("The background task \"{}\" needs the function that tells the system how the app finished it.", task.name));
    }

    if (!owner.hasOwner() || owner.isEnded()) {
        throw std::invalid_argument(std::format("The background task \"{}\" needs an owner that has not ended, whose end ends the task.", task.name));
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<float>(task.seconds));
    auto hold = std::make_unique<LifetimeSource>();
    const Lifetime held = hold->getLifetime();
    std::uint64_t id = 0;
    {
        const std::scoped_lock lock(mutex);
        id = next;
        ++next;
        entries.push_back({.id = id, .task = std::move(task), .owner = std::move(owner), .deadline = deadline, .hold = std::move(hold)});
    }

    holds.hold(std::string(kLaunchReason), held);
    changed();
    return id;
}

bool BackgroundTasks::expire(std::uint64_t id) {
    const std::optional<Entry> entry = take(id);
    if (!entry) {
        return false;
    }

    Log::warning("The system took back the time of the background task \"{}\" before the app finished it.", entry->task.name);
    ended(id, End::Expired);
    return true;
}

// The finish runs outside the lock, since the plugin may start another task from it.
bool BackgroundTasks::finish(std::uint64_t id, bool succeeded) {
    const std::optional<Entry> entry = take(id);
    if (!entry) {
        return false;
    }

    ended(id, succeeded ? End::Finished : End::Failed);
    entry->task.finish(succeeded);
    return true;
}

void BackgroundTasks::endOverdue() {
    const auto now = std::chrono::steady_clock::now();
    std::vector<Entry> overdue;
    {
        const std::scoped_lock lock(mutex);
        dropEnded();
        for (auto entry = entries.begin(); entry != entries.end();) {
            if (entry->deadline > now) {
                ++entry;
                continue;
            }

            overdue.push_back(std::move(*entry));
            entry = entries.erase(entry);
        }
    }

    for (const Entry& entry : overdue) {
        Log::warning("The background task \"{}\" ran past the {} seconds that the system gives it, so it ends as a failure before the system stops the app.", entry.task.name, entry.task.seconds);
        ended(entry.id, End::Expired);
        entry.task.finish(false);
    }
}

void BackgroundTasks::read(std::vector<Running>& running) {
    const auto now = std::chrono::steady_clock::now();
    const std::scoped_lock lock(mutex);
    dropEnded();
    running.resize(entries.size());
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const Entry& entry = entries[index];
        const std::chrono::duration<float> left = entry.deadline - now;
        running[index].id = entry.id;
        running[index].name = entry.task.name;
        running[index].seconds = std::max(0.0F, left.count());
    }
}

std::optional<BackgroundTasks::End> BackgroundTasks::findEnd(std::uint64_t id) {
    const std::scoped_lock lock(mutex);
    const auto found = std::ranges::find(ends, id, &std::pair<std::uint64_t, End>::first);
    if (found == ends.end()) {
        return std::nullopt;
    }

    return found->second;
}

bool BackgroundTasks::isRunning() {
    const std::scoped_lock lock(mutex);
    dropEnded();
    return !entries.empty();
}

void BackgroundTasks::setChange(std::function<void()> value) {
    const std::scoped_lock lock(mutex);
    change = std::move(value);
}

std::optional<BackgroundTasks::Entry> BackgroundTasks::take(std::uint64_t id) {
    const std::scoped_lock lock(mutex);
    dropEnded();
    const auto found = std::ranges::find(entries, id, &Entry::id);
    if (found == entries.end()) {
        return std::nullopt;
    }

    Entry entry = std::move(*found);
    entries.erase(found);
    return entry;
}

// The ends of the last tasks stay for the engines that read them, within a bounded list.
void BackgroundTasks::ended(std::uint64_t id, End end) {
    {
        const std::scoped_lock lock(mutex);
        keepEnd(id, end);
    }

    changed();
}

// A task whose owner ended expires, since the plugin that would tell the system how it went is gone.
void BackgroundTasks::dropEnded() {
    for (auto entry = entries.begin(); entry != entries.end();) {
        if (!entry->owner.isEnded()) {
            ++entry;
            continue;
        }

        keepEnd(entry->id, End::Expired);
        entry = entries.erase(entry);
        revision.fetch_add(1, std::memory_order_acq_rel);
    }
}

void BackgroundTasks::keepEnd(std::uint64_t id, End end) {
    ends.emplace_back(id, end);
    if (ends.size() > kKeptEnds) {
        ends.pop_front();
    }
}

void BackgroundTasks::changed() {
    revision.fetch_add(1, std::memory_order_acq_rel);
    std::function<void()> notify;
    {
        const std::scoped_lock lock(mutex);
        notify = change;
    }

    if (notify) {
        notify();
    }
}

} // namespace haylen::core
