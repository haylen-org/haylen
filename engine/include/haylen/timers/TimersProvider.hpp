// The command "haylen engine contract" generates this file from `engine/contract/timers.json`, and the digest of the rest of the file is `990953ce162993eb909da7ae4d6969f24231627f3d7e22c8140677a515212dc5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ProcessModeSourceClient.hpp"
#include "haylen/timers/TimersClient.hpp"

namespace haylen::timers {

// The base of an implementation of `haylen.timers.Timers`, whose object fills the table of the contract with the functions of the class.
class TimersProvider {
  public:
    virtual ~TimersProvider() = default;

    TimersProvider(const TimersProvider&) = delete;
    TimersProvider& operator=(const TimersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TimersClient getClient() noexcept {
        return TimersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TimersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TimersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TimersClient getInner() const noexcept {
        return TimersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle after(double seconds, HaylenCallback fired, const TimersClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle every(double seconds, HaylenCallback fired, const TimersClient::Options& options) = 0;
    virtual void cancel(HaylenHandle timer) = 0;
    virtual void pause(HaylenHandle timer) = 0;
    virtual void resume(HaylenHandle timer) = 0;
    [[nodiscard]] virtual bool isActive(HaylenHandle timer) noexcept = 0;
    [[nodiscard]] virtual bool isPaused(HaylenHandle timer) noexcept = 0;
    [[nodiscard]] virtual std::uint32_t getCount() noexcept = 0;

  protected:
    TimersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult afterEntry(void* self, double seconds, HaylenCallback fired, const HaylenTimersTimersOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimersClient::kName, "after", {{options == nullptr ? nullptr : &options->header, HAYLEN_TIMERS_TIMERS_OPTIONS_TYPE, "haylen.timers.Timers.Options"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release(fired);
            if (options != nullptr && options->header.type == HAYLEN_TIMERS_TIMERS_OPTIONS_TYPE) {
                haylen::core::ContractArguments::release<haylen::core::ProcessModeSourceClient>(options->parent);
                static_cast<TimersProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TimersProvider*>(self)->getKnownChains(), TimersClient::kName, "after");
            haylen::core::ContractArguments::requireWholeOrNone<haylen::core::ProcessModeSourceClient>(options->parent, TimersClient::kName, "after", "options.parent");
            const auto optionsValue = TimersClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<TimersProvider*>(self)->after(seconds, fired, optionsValue);
        });
        // clang-format on
    }

    static HaylenResult everyEntry(void* self, double seconds, HaylenCallback fired, const HaylenTimersTimersOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimersClient::kName, "every", {{options == nullptr ? nullptr : &options->header, HAYLEN_TIMERS_TIMERS_OPTIONS_TYPE, "haylen.timers.Timers.Options"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release(fired);
            if (options != nullptr && options->header.type == HAYLEN_TIMERS_TIMERS_OPTIONS_TYPE) {
                haylen::core::ContractArguments::release<haylen::core::ProcessModeSourceClient>(options->parent);
                static_cast<TimersProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TimersProvider*>(self)->getKnownChains(), TimersClient::kName, "every");
            haylen::core::ContractArguments::requireWholeOrNone<haylen::core::ProcessModeSourceClient>(options->parent, TimersClient::kName, "every", "options.parent");
            const auto optionsValue = TimersClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<TimersProvider*>(self)->every(seconds, fired, optionsValue);
        });
        // clang-format on
    }

    static HaylenResult cancelEntry(void* self, HaylenHandle timer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimersClient::kName, "cancel", {}}, [&] { static_cast<TimersProvider*>(self)->cancel(timer); });
    }

    static HaylenResult pauseEntry(void* self, HaylenHandle timer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimersClient::kName, "pause", {}}, [&] { static_cast<TimersProvider*>(self)->pause(timer); });
    }

    static HaylenResult resumeEntry(void* self, HaylenHandle timer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimersClient::kName, "resume", {}}, [&] { static_cast<TimersProvider*>(self)->resume(timer); });
    }

    static bool isActiveEntry(void* self, HaylenHandle timer) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TimersClient::kName, "isActive", {}}, [&]() noexcept { return static_cast<TimersProvider*>(self)->isActive(timer); });
    }

    static bool isPausedEntry(void* self, HaylenHandle timer) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TimersClient::kName, "isPaused", {}}, [&]() noexcept { return static_cast<TimersProvider*>(self)->isPaused(timer); });
    }

    static uint32_t getCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TimersClient::kName, "getCount", {}}, [&]() noexcept { return static_cast<TimersProvider*>(self)->getCount(); });
    }

    [[nodiscard]] static const HaylenTimersTimersTable& getTable() noexcept {
        static constexpr HaylenTimersTimersTable table{.after = &TimersProvider::afterEntry, .every = &TimersProvider::everyEntry, .cancel = &TimersProvider::cancelEntry, .pause = &TimersProvider::pauseEntry, .resume = &TimersProvider::resumeEntry, .isActive = &TimersProvider::isActiveEntry, .isPaused = &TimersProvider::isPausedEntry, .getCount = &TimersProvider::getCountEntry};
        return table;
    }
};

} // namespace haylen::timers
