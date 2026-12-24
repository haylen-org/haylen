// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `bbf658d3ae888b89a787f47c237a550ed1de1313077fe8315b41ba3376515009`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/gltf/ExtensionDocument3DClient.hpp"
#include "haylen/3d/gltf/ExtensionReader3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::gltf {

// The base of an implementation of `haylen.gltf.ExtensionReader3D`, whose object fills the table of the contract with the functions of the class.
class ExtensionReader3DProvider {
  public:
    virtual ~ExtensionReader3DProvider() = default;

    ExtensionReader3DProvider(const ExtensionReader3DProvider&) = delete;
    ExtensionReader3DProvider& operator=(const ExtensionReader3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ExtensionReader3DClient getClient() noexcept {
        return ExtensionReader3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ExtensionReader3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ExtensionReader3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void read(const ExtensionReader3DClient::Use& use, ExtensionDocument3DClient document) = 0;

  protected:
    ExtensionReader3DProvider() = default;

  private:
    static HaylenResult readEntry(void* self, const HaylenGltfExtensionReader3DUse* use, HaylenObject document, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, ExtensionReader3DClient::kName, "read", {{use == nullptr ? nullptr : &use->header, HAYLEN_GLTF_EXTENSION_READER3D_USE_TYPE, "haylen.gltf.ExtensionReader3D.Use"}}}, [&] {
            haylen::core::ContractChain::requireKnown(use->header.next, static_cast<ExtensionReader3DProvider*>(self)->getKnownChains(), ExtensionReader3DClient::kName, "read");
            haylen::core::ContractArguments::require(document, ExtensionReader3DClient::kName, "read", "document");
            static_cast<ExtensionReader3DProvider*>(self)->read(ExtensionReader3DClient::Use::fromC(*use), ExtensionDocument3DClient(document));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGltfExtensionReader3DTable& getTable() noexcept {
        static constexpr HaylenGltfExtensionReader3DTable table{.read = &ExtensionReader3DProvider::readEntry};
        return table;
    }
};

} // namespace haylen::gltf
