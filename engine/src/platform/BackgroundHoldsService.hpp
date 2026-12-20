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

// Provides `haylen.platform.BackgroundHolds` for a platform that suspends apps in the background, from the functions that begin and end the one task of the system that keeps the process running while any hold lasts. The system ends that time through the expiry that `begin` receives, which ends every hold that lasts, runs their expiries and ends the task. A hold keeps nothing on its owner once it ended, and its expiry goes with the last reference to the hold, which the service lets go on the frame thread, where holds start, so a hold that another thread ends keeps its expiry until the next hold or end on the frame thread.
class BackgroundHoldsService final : public BackgroundHoldsProvider {
  public:
    struct Functions {
        // The owners of the process, whose end ends their holds.
        std::function<core::LifetimesService&()> lifetimes;
        // Begins the task of the system, and returns false when the system gives the app no time in the background. The expiry may run on any thread, and the task ends with `end` after it ran.
        std::function<bool(std::function<void()> expired)> begin;
        std::function<void()> end;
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

    // Ends a hold once, which ends the task with the last one, and hands the hold to the frame thread to let go.
    void finish(const std::shared_ptr<Record>& record) noexcept;
    void expire() noexcept;
    // Lets go of the holds that ended, on the frame thread with the lock held, and returns them so the caller drops them once the lock is released.
    [[nodiscard]] std::vector<std::shared_ptr<Record>> retire(std::vector<std::shared_ptr<Record>> records) noexcept;

    Functions functions;
    std::mutex mutex;
    std::vector<std::shared_ptr<Record>> active;
    // The holds that ended on another thread, which the frame thread lets go.
    std::vector<std::shared_ptr<Record>> retired;
    std::thread::id frameThread;
    bool begun = false;
    bool expiring = false;
};

} // namespace haylen::platform
