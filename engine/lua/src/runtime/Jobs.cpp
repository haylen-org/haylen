#include "runtime/Jobs.hpp"

#include <lua.hpp>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/JobsBinding.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/lua/Runtime.hpp"
#include "runtime/Owners.hpp"
#include "varn/async/Promise.h"

namespace haylen::lua {

// The variables that close with a job run code of the app, so the jobs leave the line first.
void Jobs::stop() {
    for (const std::shared_ptr<Job>& job : std::exchange(jobs, {})) {
        job->close();
    }
}

Jobs::Job::Job(Reference coroutine, lua_State* coroutineState, Promise result) : thread(std::move(coroutine)), state(coroutineState), promise(std::move(result)) {}

void Jobs::Job::cancel() {
    if (!isActive()) {
        return;
    }

    ended = true;
    promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = "The job was cancelled.", .data = {}});
    close();
}

bool Jobs::Job::isActive() const noexcept {
    return !ended && (!ownership || ownership->isConnected());
}

void Jobs::Job::endWithOwner() {
    if (ended || !ownership || ownership->isConnected()) {
        return;
    }

    ended = true;
    promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = "The job ended with its owner.", .data = {}});
    close();
}

// A job ends like a cancelled task of Varn, so a promise that it waits for never resumes its code either.
void Jobs::Job::close() {
    lua_State* main = thread.getState();
    thread.push(main);
    varn::async::Promise::cancelTask(main, -1);
    lua_pop(main, 1);
}

std::shared_ptr<Work> Jobs::spawn(lua_State* L, int owner, Promise promise) {
    lua_State* thread = lua_newthread(L);
    Reference reference(L, -1);
    lua_pop(L, 1);
    lua_pushvalue(L, -1);
    lua_xmove(L, thread, 1);
    lua_pushcclosure(thread, &body, 1);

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

bool Jobs::isAnimating() const {
    return !jobs.empty();
}

// Jobs take turns in order, so a job that used the whole budget goes last on the next frame. The first turn of a frame always runs, so the jobs move on even in a frame whose thread was held up past the budget.
void Jobs::update() {
    // Jobs that the app cancelled or whose owner ended leave the line before the turns. The variables that close with a job may spawn others at the end of the line.
    for (std::size_t index = 0, count = jobs.size(); index < count; ++index) {
        const std::shared_ptr<Job> job = jobs[index];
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

int Jobs::body(lua_State* L) {
    lua_pushcfunction(L, &Runtime::handleMessage);
    lua_pushvalue(L, lua_upvalueindex(1));
    const int status = lua_pcallk(L, 0, LUA_MULTRET, 1, 0, &finishBody);
    return finishBody(L, status, 0);
}

int Jobs::finishBody(lua_State* L, int status, lua_KContext) {
    if (status != LUA_OK && status != LUA_YIELD) {
        return lua_error(L);
    }

    return lua_gettop(L) - 1;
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

    if (status == LUA_YIELD) {
        const bool paused = lua::core::JobsBinding::isCheckpoint(job.state, results);
        lua_pop(job.state, results);
        if (paused && !job.ended) {
            return true;
        }

        job.close();
        if (job.ended) {
            return false;
        }

        job.promise.reject("A job may only pause at \"jobs.checkpoint\". Wait for promises inside \"async.spawn\" instead.");
        return false;
    }

    // The rejection carries the stack of the job without the tab characters of a Lua traceback. A job that the app cancelled while it ran settled its promise then, so its error reaches the error screen instead.
    if (status != LUA_OK) {
        const haylen::core::AppError error = Runtime::readError(job.state, -1);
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
