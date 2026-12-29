// The command "haylen engine contract" generates this file from `engine/contract/timers.json`, and the digest of the rest of the file is `07aff069406fa0d30cba053a0eb65796ad5cbdedbd31a19a95e6b67c43a24a98`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTimers.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ProcessModeSourceClient.hpp"

namespace haylen::timers {

// The client of the service `haylen.timers.Timers`, which calls the table of its provider. The timers of one engine, which fire in the stage `haylen.stage.update` before the plugins and the scenes update.
class TimersClient final {
  public:
    // What the callback of a timer receives each time it fires.
    struct Fired {
        static constexpr std::uint64_t kType = HAYLEN_TIMERS_TIMERS_FIRED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.timers.Timers.Fired";

        HaylenHandle timer{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTimersTimersFired toC(const Fired& value) noexcept {
            HaylenTimersTimersFired result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.timer = value.timer;
            return result;
        }
        [[nodiscard]] static Fired fromC(const HaylenTimersTimersFired& value) noexcept {
            Fired result;
            result.timer = value.timer;
            result.next = value.header.next;
            return result;
        }
    };

    // How a timer runs.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_TIMERS_TIMERS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.timers.Timers.Options";

        haylen::core::ProcessMode processMode{};
        haylen::core::ProcessModeSourceClient parent{};
        bool unscaled{};
        std::uint32_t count{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTimersTimersOptions toC(const Options& value) noexcept {
            HaylenTimersTimersOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.processMode = static_cast<std::uint32_t>(value.processMode);
            result.parent = value.parent.getObject();
            result.unscaled = value.unscaled;
            result.count = value.count;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenTimersTimersOptions& value) noexcept {
            Options result;
            result.processMode = static_cast<haylen::core::ProcessMode>(value.processMode);
            result.parent = haylen::core::ProcessModeSourceClient(value.parent);
            result.unscaled = value.unscaled;
            result.count = value.count;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.timers.Timers";

    TimersClient() = default;
    explicit TimersClient(HaylenObject object) noexcept : table(static_cast<const HaylenTimersTimersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle after(double seconds, HaylenCallback fired, const TimersClient::Options& options) const {
        const HaylenTimersTimersOptions optionsValue = TimersClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->after(self, seconds, fired, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "after");
        return result;
    }

    [[nodiscard]] HaylenHandle every(double seconds, HaylenCallback fired, const TimersClient::Options& options) const {
        const HaylenTimersTimersOptions optionsValue = TimersClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->every(self, seconds, fired, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "every");
        return result;
    }

    void cancel(HaylenHandle timer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, timer, failure.getError());
        failure.check(code, kName, "cancel");
    }

    void pause(HaylenHandle timer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, timer, failure.getError());
        failure.check(code, kName, "pause");
    }

    void resume(HaylenHandle timer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resume(self, timer, failure.getError());
        failure.check(code, kName, "resume");
    }

    [[nodiscard]] bool isActive(HaylenHandle timer) const noexcept {
        return table->isActive(self, timer);
    }

    [[nodiscard]] bool isPaused(HaylenHandle timer) const noexcept {
        return table->isPaused(self, timer);
    }

    [[nodiscard]] std::uint32_t getCount() const noexcept {
        return table->getCount(self);
    }

  private:
    const HaylenTimersTimersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::timers
