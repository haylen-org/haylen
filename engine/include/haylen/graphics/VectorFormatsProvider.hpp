// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `0fc8ab48622cb247d9262314015bd305e6f0d31f98d8cb1995f6cc70bef6c04b`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/VectorFormatClient.hpp"
#include "haylen/graphics/VectorFormatsClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.VectorFormats`, whose object fills the table of the contract with the functions of the class.
class VectorFormatsProvider {
  public:
    virtual ~VectorFormatsProvider() = default;

    VectorFormatsProvider(const VectorFormatsProvider&) = delete;
    VectorFormatsProvider& operator=(const VectorFormatsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VectorFormatsClient getClient() noexcept {
        return VectorFormatsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VectorFormatsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VectorFormatsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] VectorFormatsClient getInner() const noexcept {
        return VectorFormatsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(VectorFormatClient format, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle format) = 0;

  protected:
    VectorFormatsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject format, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VectorFormatsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<VectorFormatClient>(format, VectorFormatsClient::kName, "add", "format");
            haylen::core::ContractArguments::requireOwner(owner, VectorFormatsClient::kName, "add", "owner");
            *result = static_cast<VectorFormatsProvider*>(self)->add(VectorFormatClient(format), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle format, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VectorFormatsClient::kName, "remove", {}}, [&] { static_cast<VectorFormatsProvider*>(self)->remove(format); });
    }

    [[nodiscard]] static const HaylenGraphicsVectorFormatsTable& getTable() noexcept {
        static constexpr HaylenGraphicsVectorFormatsTable table{.add = &VectorFormatsProvider::addEntry, .remove = &VectorFormatsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::graphics
