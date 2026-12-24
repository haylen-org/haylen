// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `545fc672b46842a434c9269a67ea484775bd4903c701dfee734c94a61150c4b8`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/GraphicsReadbackClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.GraphicsReadback`, whose object fills the table of the contract with the functions of the class.
class GraphicsReadbackProvider {
  public:
    virtual ~GraphicsReadbackProvider() = default;

    GraphicsReadbackProvider(const GraphicsReadbackProvider&) = delete;
    GraphicsReadbackProvider& operator=(const GraphicsReadbackProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GraphicsReadbackClient getClient() noexcept {
        return GraphicsReadbackClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GraphicsReadbackProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GraphicsReadbackProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual GraphicsReadbackClient::Copy poll() = 0;
    virtual void release() noexcept = 0;

  protected:
    GraphicsReadbackProvider() = default;

  private:
    static HaylenResult pollEntry(void* self, HaylenGpuGraphicsReadbackCopy* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsReadbackClient::kName, "poll", {}}, [&] { *result = GraphicsReadbackClient::Copy::toC(static_cast<GraphicsReadbackProvider*>(self)->poll()); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsReadbackClient::kName, "release", {}}, [&]() noexcept { static_cast<GraphicsReadbackProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenGpuGraphicsReadbackTable& getTable() noexcept {
        static constexpr HaylenGpuGraphicsReadbackTable table{.poll = &GraphicsReadbackProvider::pollEntry, .release = &GraphicsReadbackProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::gpu
