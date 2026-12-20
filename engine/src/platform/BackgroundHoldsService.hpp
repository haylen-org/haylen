#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"
#include "haylen/platform/BackgroundHoldProvider.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "haylen/platform/BackgroundHoldsProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::platform {

// Provides `haylen.platform.BackgroundHolds` for a platform that suspends apps in the background, from the functions that begin and end the one task of the system that keeps the process running while any hold lasts. The system ends that time through the expiry that `begin` receives, which ends every hold that lasts, runs their expiries and ends the task. A hold keeps nothing on its owner once it ended, and its expiry goes with the last reference to the hold, which the service lets go on the frame thread, where holds start, so a hold that another thread ends goes in the next frame through `post`.
class BackgroundHoldsService final : public BackgroundHoldsProvider {
  public:
    struct Functions {
        // The owners of the process, whose end ends their holds.
        std::function<core::LifetimesService&()> lifetimes;
        // Begins the task of the system, and returns false when the system gives the app no time in the background. The expiry may run on any thread, and the task ends with `end` after it ran.
        std::function<bool(std::function<void()> expired)> begin;
        std::function<void()> end;
        // Runs the task on the frame thread in its next frame, from any thread, also while no engine runs. Where the frame thread does not run, such as on Android while no activity or hold of the engine keeps it running, the task runs at once on the calling thread.
        std::function<void(std::function<void()> task)> post;
    };

    explicit BackgroundHoldsService(Functions value) noexcept : functions(std::move(value)) {}

    [[nodiscard]] BackgroundHoldClient hold(HaylenCallback expired, const BackgroundHoldsClient::Options& options) override;

  private:
    struct Record {
        std::string reason;
        core::ContractCallback expired;
        // The end action on the owner, which the frame thread disconnects once the hold ended.
        core::Connection ending{};
        bool ended = false;
    };

    // The object of one hold, which its holder releases once.
    class Hold final : public BackgroundHoldProvider {
      public:
        Hold(BackgroundHoldsService& owner, std::shared_ptr<Record> value) noexcept : service(owner), record(std::move(value)) {}

        void release() noexcept override;

      private:
        BackgroundHoldsService& service;
        std::shared_ptr<Record> record;
    };

    // Ends a hold once, which ends the task with the last one, and lets go of it on the frame thread.
    void finish(const std::shared_ptr<Record>& record) noexcept;
    void expire() noexcept;
    // Takes the end actions of holds that ended off their owners, on the frame thread, which then lets the holds go.
    void retire(const std::vector<std::shared_ptr<Record>>& records) noexcept;

    Functions functions;
    std::mutex mutex;
    std::vector<std::shared_ptr<Record>> active;
    std::thread::id frameThread;
    bool begun = false;
    bool expiring = false;
};

} // namespace haylen::platform
