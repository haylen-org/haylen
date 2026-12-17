// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `65ded58eef4f4f29552441a51d426dc0b94fda94a636b2bc2600ab065e5431d9`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EmbeddingClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Embedding`, whose object fills the table of the contract with the functions of the class.
class EmbeddingProvider {
  public:
    virtual ~EmbeddingProvider() = default;

    EmbeddingProvider(const EmbeddingProvider&) = delete;
    EmbeddingProvider& operator=(const EmbeddingProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EmbeddingClient getClient() noexcept {
        return EmbeddingClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool launch(EmbeddingClient::Phase phase) noexcept = 0;
    virtual void create(const EmbeddingClient::Options& options) = 0;
    virtual void start() = 0;
    virtual void frame(double seconds) noexcept = 0;
    virtual void suspend() noexcept = 0;
    virtual void resume() noexcept = 0;
    virtual void destroy() noexcept = 0;
    virtual void shutdown() noexcept = 0;
    [[nodiscard]] virtual std::int32_t getExitStatus() noexcept = 0;

  protected:
    EmbeddingProvider() = default;

  private:
    static bool launchEntry(void* self, uint32_t phase) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, EmbeddingClient::kName, "launch", {}}, [&]() noexcept { return static_cast<EmbeddingProvider*>(self)->launch(static_cast<EmbeddingClient::Phase>(phase)); });
    }

    static HaylenResult createEntry(void* self, const HaylenCoreEmbeddingOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, EmbeddingClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_EMBEDDING_OPTIONS_TYPE, "haylen.core.Embedding.Options"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<EmbeddingProvider*>(self)->getKnownChains(), EmbeddingClient::kName, "create");
            static_cast<EmbeddingProvider*>(self)->create(EmbeddingClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult startEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, EmbeddingClient::kName, "start", {}}, [&] { static_cast<EmbeddingProvider*>(self)->start(); });
    }

    static void frameEntry(void* self, double seconds) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, EmbeddingClient::kName, "frame", {}}, [&]() noexcept { static_cast<EmbeddingProvider*>(self)->frame(seconds); });
    }

    static void suspendEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, EmbeddingClient::kName, "suspend", {}}, [&]() noexcept { static_cast<EmbeddingProvider*>(self)->suspend(); });
    }

    static void resumeEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, EmbeddingClient::kName, "resume", {}}, [&]() noexcept { static_cast<EmbeddingProvider*>(self)->resume(); });
    }

    static void destroyEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, EmbeddingClient::kName, "destroy", {}}, [&]() noexcept { static_cast<EmbeddingProvider*>(self)->destroy(); });
    }

    static void shutdownEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, EmbeddingClient::kName, "shutdown", {}}, [&]() noexcept { static_cast<EmbeddingProvider*>(self)->shutdown(); });
    }

    static int32_t getExitStatusEntry(void* self) noexcept {
        return core::ContractGuard::call([&]() noexcept { return static_cast<EmbeddingProvider*>(self)->getExitStatus(); });
    }

    [[nodiscard]] static const HaylenCoreEmbeddingTable& getTable() noexcept {
        static constexpr HaylenCoreEmbeddingTable table{.launch = &EmbeddingProvider::launchEntry, .create = &EmbeddingProvider::createEntry, .start = &EmbeddingProvider::startEntry, .frame = &EmbeddingProvider::frameEntry, .suspend = &EmbeddingProvider::suspendEntry, .resume = &EmbeddingProvider::resumeEntry, .destroy = &EmbeddingProvider::destroyEntry, .shutdown = &EmbeddingProvider::shutdownEntry, .getExitStatus = &EmbeddingProvider::getExitStatusEntry};
        return table;
    }
};

} // namespace haylen::core
