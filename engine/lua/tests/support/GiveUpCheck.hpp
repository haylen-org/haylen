#pragma once

#include <atomic>
#include <cstddef>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::test {

// Checks that the asynchronous calls of Lua give up when their owner ends or their cancellation is cancelled first. While it lives it holds every worker of the task pool, so the work of the calls waits and only the owner or the cancellation settles them, and it lets them go when it ends. It gives Lua the globals `owner` and `cancellation` and the function `giveUp(call, way, promise)`, which expects the promise to reject with the code `cancelled` and the sentence of the call.
class GiveUpCheck final {
  public:
    explicit GiveUpCheck(LuaFixture& value) : fixture(value), released(release.get_future().share()) {
        fixture.runLua(kGlobals);

        core::JobSystem& jobs = fixture.engine().getJobs();
        const std::size_t workers = jobs.getWorkerCount();
        const auto started = std::make_shared<std::atomic<std::size_t>>(0);
        for (std::size_t worker = 0; worker < workers; ++worker) {
            // clang-format off
            holds.push_back(jobs.schedule([started, held = released] {
                started->fetch_add(1);
                held.wait();
            }));
            // clang-format on
        }

        if (!fixture.frameUntil([started, workers] { return started->load() == workers; })) {
            release.set_value();
            throw std::runtime_error("The workers of the task pool did not start the jobs that hold them.");
        }
    }

    ~GiveUpCheck() {
        release.set_value();
    }

    GiveUpCheck(const GiveUpCheck&) = delete;
    GiveUpCheck& operator=(const GiveUpCheck&) = delete;

    // Plays frames until every promise that `giveUp` watches settled, and returns each call that settled another way with how it settled, or an empty string.
    [[nodiscard]] std::string settle() {
        if (!fixture.frameUntil([this] { return fixture.lua("return waiting()") == "false"; })) {
            return "Not every call settled.";
        }

        return fixture.lua("return wrong()");
    }

  private:
    // clang-format off
    static constexpr const char* kGlobals = R"(
        owner, cancellation, expected, settled = {}, require('haylen').newCancellation(), {}, {}
        function giveUp(call, way, promise)
            local key = call .. ' ' .. way
            expected[key] = 'The call "' .. call .. '" was cancelled. cancelled'
            require('async').spawn(function()
                local _, message, failure = promise:await()
                settled[key] = failure and (message .. ' ' .. failure.code) or 'resolved'
            end)
        end
        function waiting()
            for key in pairs(expected) do
                if settled[key] == nil then return true end
            end
            return false
        end
        function wrong()
            local list = {}
            for key, text in pairs(expected) do
                if settled[key] ~= text then list[#list + 1] = key .. ': ' .. settled[key] end
            end
            table.sort(list)
            return table.concat(list, ', ')
        end
    )";
    // clang-format on

    LuaFixture& fixture;
    std::promise<void> release;
    std::shared_future<void> released;
    std::vector<core::TaskHandle> holds;
};

} // namespace haylen::test
