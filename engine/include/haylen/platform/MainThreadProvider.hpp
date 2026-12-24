// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f828e81046341539ba1b02ab00c3a23494bb500ee6fe7bfd19c69fed62982816`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/MainThreadClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.MainThread`, whose object fills the table of the contract with the functions of the class.
class MainThreadProvider {
  public:
    virtual ~MainThreadProvider() = default;

    MainThreadProvider(const MainThreadProvider&) = delete;
    MainThreadProvider& operator=(const MainThreadProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MainThreadClient getClient() noexcept {
        return MainThreadClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MainThreadProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MainThreadProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void run(HaylenCallback work, const MainThreadClient::Options& options) = 0;

  protected:
    MainThreadProvider() = default;

  private:
    static HaylenResult runEntry(void* self, HaylenCallback work, const HaylenPlatformMainThreadOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MainThreadClient::kName, "run", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_MAIN_THREAD_OPTIONS_TYPE, "haylen.platform.MainThread.Options"}}}, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MainThreadProvider*>(self)->getKnownChains(), MainThreadClient::kName, "run");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release(work);
                static_cast<MainThreadProvider*>(self)->releaseChain(options->header.next);
            });
            static_cast<MainThreadProvider*>(self)->run(work, MainThreadClient::Options::fromC(*options));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformMainThreadTable& getTable() noexcept {
        static constexpr HaylenPlatformMainThreadTable table{.run = &MainThreadProvider::runEntry};
        return table;
    }
};

} // namespace haylen::platform
