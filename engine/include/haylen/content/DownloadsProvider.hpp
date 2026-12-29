// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `a6e9be00fdd9cb7e9264e951ce67e0e3bbb96f6c4d58f0c879da0fa26b985e47`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/content/DownloadsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.Downloads`, whose object fills the table of the contract with the functions of the class.
class DownloadsProvider {
  public:
    virtual ~DownloadsProvider() = default;

    DownloadsProvider(const DownloadsProvider&) = delete;
    DownloadsProvider& operator=(const DownloadsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DownloadsClient getClient() noexcept {
        return DownloadsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DownloadsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DownloadsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DownloadsClient getInner() const noexcept {
        return DownloadsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual DownloadsClient::State getState() = 0;
    [[nodiscard]] virtual bool isLocal(std::string_view path) = 0;
    [[nodiscard]] virtual bool isGroupLocal(std::string_view group) = 0;
    virtual void prefetch(std::span<const HaylenString> paths, HaylenOwner owner, HaylenCallback finished) = 0;
    virtual void check(HaylenOwner owner, HaylenCallback checked) = 0;
    virtual void download(HaylenOwner owner, HaylenCallback finished) = 0;
    virtual void apply() = 0;
    virtual void cancel() noexcept = 0;

  protected:
    DownloadsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getStateEntry(void* self, HaylenContentDownloadsState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DownloadsClient::kName, "getState", {}}, [&] { *result = DownloadsClient::State::toC(static_cast<DownloadsProvider*>(self)->getState()); });
    }

    static HaylenResult isLocalEntry(void* self, HaylenString path, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DownloadsClient::kName, "isLocal", {}}, [&] { *result = static_cast<DownloadsProvider*>(self)->isLocal(haylen::core::ContractValues::fromC(path)); });
    }

    static HaylenResult isGroupLocalEntry(void* self, HaylenString group, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DownloadsClient::kName, "isGroupLocal", {}}, [&] { *result = static_cast<DownloadsProvider*>(self)->isGroupLocal(haylen::core::ContractValues::fromC(group)); });
    }

    static HaylenResult prefetchEntry(void* self, const HaylenString* paths, size_t pathsCount, HaylenOwner owner, HaylenCallback finished, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DownloadsClient::kName, "prefetch", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(finished);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<DownloadsProvider*>(self)->prefetch(pathsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(paths, pathsCount), owner, finished);
        });
        // clang-format on
    }

    static HaylenResult checkEntry(void* self, HaylenOwner owner, HaylenCallback checked, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DownloadsClient::kName, "check", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(checked);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<DownloadsProvider*>(self)->check(owner, checked);
        });
        // clang-format on
    }

    static HaylenResult downloadEntry(void* self, HaylenOwner owner, HaylenCallback finished, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DownloadsClient::kName, "download", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(finished);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<DownloadsProvider*>(self)->download(owner, finished);
        });
        // clang-format on
    }

    static HaylenResult applyEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DownloadsClient::kName, "apply", {}}, [&] { static_cast<DownloadsProvider*>(self)->apply(); });
    }

    static void cancelEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DownloadsClient::kName, "cancel", {}}, [&]() noexcept { static_cast<DownloadsProvider*>(self)->cancel(); });
    }

    [[nodiscard]] static const HaylenContentDownloadsTable& getTable() noexcept {
        static constexpr HaylenContentDownloadsTable table{.getState = &DownloadsProvider::getStateEntry, .isLocal = &DownloadsProvider::isLocalEntry, .isGroupLocal = &DownloadsProvider::isGroupLocalEntry, .prefetch = &DownloadsProvider::prefetchEntry, .check = &DownloadsProvider::checkEntry, .download = &DownloadsProvider::downloadEntry, .apply = &DownloadsProvider::applyEntry, .cancel = &DownloadsProvider::cancelEntry};
        return table;
    }
};

} // namespace haylen::content
