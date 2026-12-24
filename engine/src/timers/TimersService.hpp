#pragma once

#include <cstdint>
#include <functional>
#include <unordered_map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/timers/TimersClient.hpp"
#include "haylen/timers/TimersProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::timers {

// The provider of `haylen.timers.Timers`, which starts the timers of plugins on the scheduler of the timers plugin. A cancelled timer never runs again and the scheduler releases its callback on the frame thread once the update that follows ends, the end of its owner releases the callback at once, and its handle goes stale once the update that ended it is over.
class TimersService final : public TimersProvider {
  public:
    explicit TimersService(core::TimerScheduler& scheduler) noexcept : timers(scheduler) {}

    // Takes the owners of the kernel, which turn the owners of the timers into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle after(double seconds, HaylenCallback fired, const TimersClient::Options& options) override;
    [[nodiscard]] HaylenHandle every(double seconds, HaylenCallback fired, const TimersClient::Options& options) override;
    void cancel(HaylenHandle timer) override;
    void pause(HaylenHandle timer) override;
    void resume(HaylenHandle timer) override;
    [[nodiscard]] bool isActive(HaylenHandle timer) noexcept override;
    [[nodiscard]] bool isPaused(HaylenHandle timer) noexcept override;
    [[nodiscard]] std::uint32_t getCount() noexcept override;

    // Forgets the timers that ended, so their handles go stale.
    void forgetEnded();

  private:
    [[nodiscard]] std::function<void()> makeRun(HaylenCallback fired, HaylenHandle id, double seconds, HaylenOwner owner);
    [[nodiscard]] core::TimerScheduler::Options toScheduled(const TimersClient::Options& options, std::function<core::ProcessMode()> parentMode) const;
    [[nodiscard]] HaylenHandle keep(core::Connection connection);
    [[nodiscard]] core::Connection& find(HaylenHandle timer);

    core::TimerScheduler& timers;
    core::LifetimesService* lifetimes = nullptr;
    std::unordered_map<HaylenHandle, core::Connection> started;
    HaylenHandle next = 1;
};

} // namespace haylen::timers
