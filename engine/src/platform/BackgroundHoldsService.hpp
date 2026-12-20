#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"
#include "haylen/platform/BackgroundHoldProvider.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "haylen/platform/BackgroundHoldsProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::platform {

// Provides `haylen.platform.BackgroundHolds` for a platform that suspends apps in the background, from the functions that begin and end the one task of the system that keeps the process running while any hold lasts. The system ends that time through the expiry that `begin` receives, which ends every hold that lasts, runs their expiries and ends the task. The service releases the expiry of a hold on the frame thread, where holds start and owners end, so a hold that a worker releases keeps its expiry until its owner ends.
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
        bool ended = false;
        // Whether the expiry runs, which keeps it until it returned.
        bool expiring = false;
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

    // Ends a hold once, which ends the task with the last one, and releases its expiry on the frame thread.
    void finish(Record& record) noexcept;
    void expire() noexcept;

    Functions functions;
    std::mutex mutex;
    std::vector<std::shared_ptr<Record>> active;
    std::thread::id frameThread;
    bool begun = false;
    bool expiring = false;
};

} // namespace haylen::platform
