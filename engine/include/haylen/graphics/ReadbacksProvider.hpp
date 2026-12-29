// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `212bd8694e769150ea40beb166d091d2fda8be6c22c8ed05e0fb1763e4022954`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/PixelLayout.hpp"
#include "haylen/graphics/ReadbacksClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.Readbacks`, whose object fills the table of the contract with the functions of the class.
class ReadbacksProvider {
  public:
    virtual ~ReadbacksProvider() = default;

    ReadbacksProvider(const ReadbacksProvider&) = delete;
    ReadbacksProvider& operator=(const ReadbacksProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ReadbacksClient getClient() noexcept {
        return ReadbacksClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ReadbacksProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ReadbacksProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ReadbacksClient getInner() const noexcept {
        return ReadbacksClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void readTexture(HaylenHandle texture, const ReadbacksClient::Layer& layer, HaylenOwner owner, HaylenCallback read) = 0;
    virtual void readTarget(HaylenHandle target, haylen::gpu::PixelLayout layout, HaylenOwner owner, HaylenCallback read) = 0;

  protected:
    ReadbacksProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult readTextureEntry(void* self, HaylenHandle texture, const HaylenGraphicsReadbacksLayer* layer, HaylenOwner owner, HaylenCallback read, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ReadbacksClient::kName, "readTexture", {{layer == nullptr ? nullptr : &layer->header, HAYLEN_GRAPHICS_READBACKS_LAYER_TYPE, "haylen.graphics.Readbacks.Layer"}}}, [&]() noexcept {
            if (layer != nullptr && layer->header.type == HAYLEN_GRAPHICS_READBACKS_LAYER_TYPE) {
                static_cast<ReadbacksProvider*>(self)->releaseChain(layer->header.next);
            }
            haylen::core::ContractArguments::release(read);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(layer->header.next, static_cast<ReadbacksProvider*>(self)->getKnownChains(), ReadbacksClient::kName, "readTexture");
            const auto layerValue = ReadbacksClient::Layer::fromC(*layer);
            handed.pass();
            static_cast<ReadbacksProvider*>(self)->readTexture(texture, layerValue, owner, read);
        });
        // clang-format on
    }

    static HaylenResult readTargetEntry(void* self, HaylenHandle target, uint32_t layout, HaylenOwner owner, HaylenCallback read, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ReadbacksClient::kName, "readTarget", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(read);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<ReadbacksProvider*>(self)->readTarget(target, static_cast<haylen::gpu::PixelLayout>(layout), owner, read);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGraphicsReadbacksTable& getTable() noexcept {
        static constexpr HaylenGraphicsReadbacksTable table{.readTexture = &ReadbacksProvider::readTextureEntry, .readTarget = &ReadbacksProvider::readTargetEntry};
        return table;
    }
};

} // namespace haylen::graphics
