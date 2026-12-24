// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `0b9a5999134804d15ab1d4b8ccd509030438775023476e9b46481d43ae0ff24a`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/GraphicsPacerClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.GraphicsPacer`, whose object fills the table of the contract with the functions of the class.
class GraphicsPacerProvider {
  public:
    virtual ~GraphicsPacerProvider() = default;

    GraphicsPacerProvider(const GraphicsPacerProvider&) = delete;
    GraphicsPacerProvider& operator=(const GraphicsPacerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GraphicsPacerClient getClient() noexcept {
        return GraphicsPacerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GraphicsPacerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GraphicsPacerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void play() = 0;
    virtual void release() noexcept = 0;

  protected:
    GraphicsPacerProvider() = default;

  private:
    static HaylenResult playEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GraphicsPacerClient::kName, "play", {}}, [&] { static_cast<GraphicsPacerProvider*>(self)->play(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GraphicsPacerClient::kName, "release", {}}, [&]() noexcept { static_cast<GraphicsPacerProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenGpuGraphicsPacerTable& getTable() noexcept {
        static constexpr HaylenGpuGraphicsPacerTable table{.play = &GraphicsPacerProvider::playEntry, .release = &GraphicsPacerProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::gpu
