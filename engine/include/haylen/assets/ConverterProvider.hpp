// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `bd90affe299dd6e892b6388a88fc1c0ff89ffbf81ae1813c90addd8df0f16ba6`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/assets/AssetClient.hpp"
#include "haylen/assets/ConverterClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::assets {

// The base of an implementation of `haylen.assets.Converter`, whose object fills the table of the contract with the functions of the class.
class ConverterProvider {
  public:
    virtual ~ConverterProvider() = default;

    ConverterProvider(const ConverterProvider&) = delete;
    ConverterProvider& operator=(const ConverterProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ConverterClient getClient() noexcept {
        return ConverterClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ConverterProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ConverterProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void convert(haylen::io::PackageReaderClient file, const AssetClient::Request& request, HaylenSink chunks) = 0;

  protected:
    ConverterProvider() = default;

  private:
    static HaylenResult convertEntry(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenSink chunks, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Worker, ConverterClient::kName, "convert", {{request == nullptr ? nullptr : &request->header, HAYLEN_ASSETS_ASSET_REQUEST_TYPE, "haylen.assets.Asset.Request"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file);
            if (request != nullptr && request->header.type == HAYLEN_ASSETS_ASSET_REQUEST_TYPE) {
                static_cast<ConverterProvider*>(self)->releaseChain(request->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<ConverterProvider*>(self)->getKnownChains(), ConverterClient::kName, "convert");
            haylen::core::ContractArguments::requireWhole<haylen::io::PackageReaderClient>(file, ConverterClient::kName, "convert", "file");
            const auto requestValue = AssetClient::Request::fromC(*request);
            handed.pass();
            static_cast<ConverterProvider*>(self)->convert(haylen::io::PackageReaderClient(file), requestValue, chunks);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAssetsConverterTable& getTable() noexcept {
        static constexpr HaylenAssetsConverterTable table{.convert = &ConverterProvider::convertEntry};
        return table;
    }
};

} // namespace haylen::assets
