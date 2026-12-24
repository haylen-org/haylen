// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `fa09bf64ddb9031e3e59887c0605f5f1ba0aaecb68b8dd3952f4caba66f6cf34`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/assets/AssetClient.hpp"
#include "haylen/assets/TypeClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::assets {

// The base of an implementation of `haylen.assets.Type`, whose object fills the table of the contract with the functions of the class.
class TypeProvider {
  public:
    virtual ~TypeProvider() = default;

    TypeProvider(const TypeProvider&) = delete;
    TypeProvider& operator=(const TypeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TypeClient getClient() noexcept {
        return TypeClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TypeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TypeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual TypeClient::Description describe() noexcept = 0;
    virtual void listExtensions(HaylenSink /*extensions*/) noexcept {}
    virtual void listOptions(HaylenSink /*options*/) noexcept {}
    [[nodiscard]] virtual AssetClient decode(haylen::io::PackageReaderClient file, const AssetClient::Request& request) = 0;

  protected:
    TypeProvider() = default;

  private:
    static void describeEntry(void* self, HaylenAssetsTypeDescription* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TypeClient::kName, "describe", {}}, [&]() noexcept { *result = TypeClient::Description::toC(static_cast<TypeProvider*>(self)->describe()); });
    }

    static void listExtensionsEntry(void* self, HaylenSink extensions) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TypeClient::kName, "listExtensions", {}}, [&]() noexcept { static_cast<TypeProvider*>(self)->listExtensions(extensions); });
    }

    static void listOptionsEntry(void* self, HaylenSink options) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TypeClient::kName, "listOptions", {}}, [&]() noexcept { static_cast<TypeProvider*>(self)->listOptions(options); });
    }

    static HaylenResult decodeEntry(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Worker, TypeClient::kName, "decode", {{request == nullptr ? nullptr : &request->header, HAYLEN_ASSETS_ASSET_REQUEST_TYPE, "haylen.assets.Asset.Request"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file);
            if (request != nullptr && request->header.type == HAYLEN_ASSETS_ASSET_REQUEST_TYPE) {
                static_cast<TypeProvider*>(self)->releaseChain(request->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<TypeProvider*>(self)->getKnownChains(), TypeClient::kName, "decode");
            haylen::core::ContractArguments::requireWhole<haylen::io::PackageReaderClient>(file, TypeClient::kName, "decode", "file");
            const auto requestValue = AssetClient::Request::fromC(*request);
            handed.pass();
            *result = static_cast<TypeProvider*>(self)->decode(haylen::io::PackageReaderClient(file), requestValue).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAssetsTypeTable& getTable() noexcept {
        static constexpr HaylenAssetsTypeTable table{.describe = &TypeProvider::describeEntry, .listExtensions = &TypeProvider::listExtensionsEntry, .listOptions = &TypeProvider::listOptionsEntry, .decode = &TypeProvider::decodeEntry};
        return table;
    }
};

} // namespace haylen::assets
