// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `b5164879ba3aabba81f64c470ee1a6ea016c9345b03ce0f6fb88888f6f9c4fca`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/GraphicsQueueClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.GraphicsQueue`, whose object fills the table of the contract with the functions of the class.
class GraphicsQueueProvider {
  public:
    virtual ~GraphicsQueueProvider() = default;

    GraphicsQueueProvider(const GraphicsQueueProvider&) = delete;
    GraphicsQueueProvider& operator=(const GraphicsQueueProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GraphicsQueueClient getClient() noexcept {
        return GraphicsQueueClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GraphicsQueueProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GraphicsQueueProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void post(HaylenCallback work) = 0;

  protected:
    GraphicsQueueProvider() = default;

  private:
    static HaylenResult postEntry(void* self, HaylenCallback work, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<GraphicsQueueProvider*>(self)->post(work); });
    }

    [[nodiscard]] static const HaylenGpuGraphicsQueueTable& getTable() noexcept {
        static constexpr HaylenGpuGraphicsQueueTable table{.post = &GraphicsQueueProvider::postEntry};
        return table;
    }
};

} // namespace haylen::gpu
