// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `c5884b18348626b211d771750a4e69568c029e29080a3cfcc4829dec90d9e303`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/FrameSourceClient.hpp"
#include "haylen/graphics/FrameSourcesClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.FrameSources`, whose object fills the table of the contract with the functions of the class.
class FrameSourcesProvider {
  public:
    virtual ~FrameSourcesProvider() = default;

    FrameSourcesProvider(const FrameSourcesProvider&) = delete;
    FrameSourcesProvider& operator=(const FrameSourcesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FrameSourcesClient getClient() noexcept {
        return FrameSourcesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FrameSourcesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FrameSourcesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FrameSourcesClient getInner() const noexcept {
        return FrameSourcesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(FrameSourceClient source, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle source) = 0;
    [[nodiscard]] virtual std::uint64_t addEntry(HaylenHandle source, std::uint64_t entry, std::int32_t order) = 0;
    virtual void addOffscreenEntry(HaylenHandle source, std::uint64_t entry) = 0;

  protected:
    FrameSourcesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourcesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<FrameSourceClient>(source, FrameSourcesClient::kName, "add", "source");
            haylen::core::ContractArguments::requireOwner(owner, FrameSourcesClient::kName, "add", "owner");
            *result = static_cast<FrameSourcesProvider*>(self)->add(FrameSourceClient(source), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle source, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourcesClient::kName, "remove", {}}, [&] { static_cast<FrameSourcesProvider*>(self)->remove(source); });
    }

    static HaylenResult addEntryEntry(void* self, HaylenHandle source, uint64_t entry, int32_t order, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourcesClient::kName, "addEntry", {}}, [&] { *result = static_cast<FrameSourcesProvider*>(self)->addEntry(source, entry, order); });
    }

    static HaylenResult addOffscreenEntryEntry(void* self, HaylenHandle source, uint64_t entry, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourcesClient::kName, "addOffscreenEntry", {}}, [&] { static_cast<FrameSourcesProvider*>(self)->addOffscreenEntry(source, entry); });
    }

    [[nodiscard]] static const HaylenGraphicsFrameSourcesTable& getTable() noexcept {
        static constexpr HaylenGraphicsFrameSourcesTable table{.add = &FrameSourcesProvider::addEntry, .remove = &FrameSourcesProvider::removeEntry, .addEntry = &FrameSourcesProvider::addEntryEntry, .addOffscreenEntry = &FrameSourcesProvider::addOffscreenEntryEntry};
        return table;
    }
};

} // namespace haylen::graphics
