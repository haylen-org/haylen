// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `7434ef314e7dd53529d3dbca5913042c0e2c0b49a0bc2633718139aa290120f7`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/gltf/ExtensionDocumentClient.hpp"
#include "haylen/3d/gltf/ExtensionReaderClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::gltf {

// The base of an implementation of `haylen.gltf.ExtensionReader`, whose object fills the table of the contract with the functions of the class.
class ExtensionReaderProvider {
  public:
    virtual ~ExtensionReaderProvider() = default;

    ExtensionReaderProvider(const ExtensionReaderProvider&) = delete;
    ExtensionReaderProvider& operator=(const ExtensionReaderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ExtensionReaderClient getClient() noexcept {
        return ExtensionReaderClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ExtensionReaderProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ExtensionReaderProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void read(const ExtensionReaderClient::Use& use, ExtensionDocumentClient document) = 0;

  protected:
    ExtensionReaderProvider() = default;

  private:
    static HaylenResult readEntry(void* self, const HaylenGltfExtensionReaderUse* use, HaylenObject document, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, ExtensionReaderClient::kName, "read", {{use == nullptr ? nullptr : &use->header, HAYLEN_GLTF_EXTENSION_READER_USE_TYPE, "haylen.gltf.ExtensionReader.Use"}}}, [&] {
            haylen::core::ContractChain::requireKnown(use->header.next, static_cast<ExtensionReaderProvider*>(self)->getKnownChains(), ExtensionReaderClient::kName, "read");
            haylen::core::ContractArguments::require(document, ExtensionReaderClient::kName, "read", "document");
            static_cast<ExtensionReaderProvider*>(self)->read(ExtensionReaderClient::Use::fromC(*use), ExtensionDocumentClient(document));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGltfExtensionReaderTable& getTable() noexcept {
        static constexpr HaylenGltfExtensionReaderTable table{.read = &ExtensionReaderProvider::readEntry};
        return table;
    }
};

} // namespace haylen::gltf
