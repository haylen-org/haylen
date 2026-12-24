// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `62f7372c0f9b945a93519ae04ab096c8a0a0b962615e295326869c90367464df`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/gltf/ExtensionReaderClient.hpp"
#include "haylen/3d/gltf/ExtensionsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::gltf {

// The base of an implementation of `haylen.gltf.Extensions`, whose object fills the table of the contract with the functions of the class.
class ExtensionsProvider {
  public:
    virtual ~ExtensionsProvider() = default;

    ExtensionsProvider(const ExtensionsProvider&) = delete;
    ExtensionsProvider& operator=(const ExtensionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ExtensionsClient getClient() noexcept {
        return ExtensionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ExtensionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ExtensionsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view name, ExtensionReaderClient reader, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle extension) = 0;

  protected:
    ExtensionsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject reader, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ExtensionsClient::kName, "add", {}}, [&] { *result = static_cast<ExtensionsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), ExtensionReaderClient(reader), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle extension, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ExtensionsClient::kName, "remove", {}}, [&] { static_cast<ExtensionsProvider*>(self)->remove(extension); });
    }

    [[nodiscard]] static const HaylenGltfExtensionsTable& getTable() noexcept {
        static constexpr HaylenGltfExtensionsTable table{.add = &ExtensionsProvider::addEntry, .remove = &ExtensionsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::gltf
