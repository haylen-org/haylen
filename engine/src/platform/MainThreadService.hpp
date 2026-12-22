#pragma once

#include <exception>
#include <functional>
#include <memory>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/platform/MainThreadProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::platform {

// Provides `haylen.platform.MainThread` for a platform of the engine from the functions that run a task on the main thread of the system and on the frame thread. Each work runs on the main thread unless its owner ended before, and goes back to the frame thread, which releases it and raises its failure as an error of the engine.
class MainThreadService final : public MainThreadProvider {
  public:
    struct Functions {
        // The owners of the process, whose end drops their works.
        std::function<core::LifetimesService&()> lifetimes;
        // Runs the task on the main thread later than the call, in the order of the calls, from the frame thread.
        std::function<void(std::function<void()> task)> dispatch;
        // Runs the task on the frame thread later than the call, from the main thread.
        std::function<void(std::function<void()> task)> post;
        // Whether the main thread is the frame thread.
        bool frameOnMain = false;
    };

    explicit MainThreadService(Functions value) noexcept;

    void run(HaylenCallback work, const MainThreadClient::Options& options) override;

  private:
    struct Record {
        core::ContractCallback work;
        core::Lifetime owner;
        std::exception_ptr failure;
    };

    void perform(const std::shared_ptr<Record>& record);
    static void finish(const std::shared_ptr<Record>& record);

    Functions functions;
};

} // namespace haylen::platform
