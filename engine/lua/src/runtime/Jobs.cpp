#include "runtime/Jobs.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/JobsBinding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "runtime/Owners.hpp"
#include "varn/async/Promise.h"

namespace haylen::lua {

void Jobs::stop() {
    jobs.clear();
}

Jobs::Job::Job(Reference coroutine, lua_State* coroutineState, Promise result) : thread(std::move(coroutine)), state(coroutineState), promise(std::move(result)) {}

void Jobs::Job::cancel() {
    if (!isActive()) {
        return;
    }

    ended = true;
    promise.rejectHandled(Promise::Failure{.code = "cancelled", .message = "The job was cancelled.", .data = {}});
}

bool Jobs::Job::isActive() const noexcept {
    return !ended && (!ownership || ownership->isConnected());
}

void Jobs::Job::endWithOwner() {
    if (ended || !ownership || ownership->isConnected()) {
        return;
    }

    ended = true;
    promise.rejectHandled(Promise::Failure{.code = "cancelled", .message = "The job ended with its owner.", .data = {}});
}

std::shared_ptr<Work> Jobs::spawn(lua_State* L, int owner, Promise promise) {
    lua_State* thread = lua_newthread(L);
    Reference reference(L, -1);
    lua_pop(L, 1);
    lua_pushvalue(L, -1);
    lua_xmove(L, thread, 1);

    auto job = std::make_shared<Job>(std::move(reference), thread, std::move(promise));
    if (owner != 0) {
        job->ownership = std::make_shared<Ownership>();
        Owners::add(L, owner, haylen::core::Connection(job->ownership));
    }

    jobs.push_back(job);
    return job;
}

std::size_t Jobs::getRunningCount() const {
    const auto waiting = std::ranges::count_if(jobs, [](const std::shared_ptr<Job>& job) { return job->isActive(); });
    return static_cast<std::size_t>(waiting) + (current != nullptr ? 1 : 0);
}

void Jobs::setBudget(std::chrono::microseconds value) {
    if (value.count() <= 0) {
        throw std::invalid_argument("The job budget must be a positive number of milliseconds.");
    }

    budget = value;
}

bool Jobs::isOutOfTime(lua_State* L) const {
    if (current == nullptr || L != current->state) {
        throw std::logic_error("A \"jobs.checkpoint\" call only runs inside a job started with \"jobs.spawn\".");
    }

    return !current->isActive() || std::chrono::steady_clock::now() >= deadline;
}

// Jobs take turns in order, so a job that used the whole budget goes last on the next frame. The first turn of a frame always runs, so the jobs move on even in a frame whose thread was held up past the budget.
bool Jobs::isAnimating() const {
    return !jobs.empty();
}

void Jobs::update() {
    // Jobs that the app cancelled or whose owner ended leave the line before the turns.
    for (const std::shared_ptr<Job>& job : jobs) {
        job->endWithOwner();
    }

    std::erase_if(jobs, [](const std::shared_ptr<Job>& job) { return job->ended; });

    const auto now = std::chrono::steady_clock::now();
    const auto remaining = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::time_point::max() - now);
    deadline = budget >= remaining ? std::chrono::steady_clock::time_point::max() : now + budget;
    const std::size_t turns = jobs.size();
    for (std::size_t turn = 0; turn < turns && (turn == 0 || std::chrono::steady_clock::now() < deadline); ++turn) {
        std::shared_ptr<Job> job = std::move(jobs.front());
        jobs.pop_front();

        if (resume(*job)) {
            jobs.push_back(std::move(job));
        }
    }
}

bool Jobs::resume(Job& job) {
    lua_State* main = job.thread.getState();

    job.endWithOwner();
    if (job.ended) {
        return false;
    }

    int results = 0;
    current = &job;
    const int status = lua_resume(job.state, main, 0, &results);
    current = nullptr;

    // A job that waits for anything else ends there like a cancelled task of Varn, so a promise it waits for never resumes its code.
    if (status == LUA_YIELD) {
        const bool paused = lua::core::JobsBinding::isCheckpoint(job.state, results);
        lua_pop(job.state, results);

        if (paused) {
            return !job.ended;
        }

        job.thread.push(main);
        varn::async::Promise::cancelTask(main, -1);
        lua_pop(main, 1);
        if (job.ended) {
            return false;
        }

        job.promise.reject("A job may only pause at \"jobs.checkpoint\". Wait for promises inside \"async.spawn\" instead.");
        return false;
    }

    // The failed coroutine keeps its stack, so the rejection carries the stack of the job without the tab characters of a Lua traceback. A job that the app cancelled while it ran settled its promise then, so its error reaches the error screen instead.
    if (status != LUA_OK) {
        const char* message = lua_tostring(job.state, -1);
        const haylen::core::AppError error = Runtime::captureError(job.state, message != nullptr ? message : "The job failed with an error that is not a string.", 0);
        if (job.ended) {
            Runtime::reportError(main, error);
            return false;
        }

        job.promise.reject(std::string(error.what()) + "\n" + error.getTraceback());
        return false;
    }

    if (job.ended) {
        return false;
    }

    if (results == 0) {
        job.promise.resolveWith([](lua_State* state) { lua_pushnil(state); });
        return false;
    }

    auto value = std::make_shared<Reference>(job.state, -results);
    lua_pop(job.state, results);
    job.promise.resolveWith([value](lua_State* state) { value->push(state); });
    return false;
}

} // namespace haylen::lua
