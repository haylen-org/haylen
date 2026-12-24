// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `506b24ef16c20e3826fc6c1d39a9a3a4753f7ffe03e0cc22e4e323510216b38c`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/GraphicsPreparationClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.GraphicsPreparation`, whose object fills the table of the contract with the functions of the class.
class GraphicsPreparationProvider {
  public:
    virtual ~GraphicsPreparationProvider() = default;

    GraphicsPreparationProvider(const GraphicsPreparationProvider&) = delete;
    GraphicsPreparationProvider& operator=(const GraphicsPreparationProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GraphicsPreparationClient getClient() noexcept {
        return GraphicsPreparationClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GraphicsPreparationProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GraphicsPreparationProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool isDone() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    GraphicsPreparationProvider() = default;

  private:
    static bool isDoneEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsPreparationClient::kName, "isDone", {}}, [&]() noexcept { return static_cast<GraphicsPreparationProvider*>(self)->isDone(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsPreparationClient::kName, "release", {}}, [&]() noexcept { static_cast<GraphicsPreparationProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenGpuGraphicsPreparationTable& getTable() noexcept {
        static constexpr HaylenGpuGraphicsPreparationTable table{.isDone = &GraphicsPreparationProvider::isDoneEntry, .release = &GraphicsPreparationProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::gpu
