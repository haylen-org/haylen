// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `87f28df7f38f574f2b9d070a697d3dabdc897e0ad765c00825aa2c74f35e8a7c`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/assets/AssetClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::assets {

// The base of an implementation of `haylen.assets.Asset`, whose object fills the table of the contract with the functions of the class.
class AssetProvider {
  public:
    virtual ~AssetProvider() = default;

    AssetProvider(const AssetProvider&) = delete;
    AssetProvider& operator=(const AssetProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AssetClient getClient() noexcept {
        return AssetClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AssetProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AssetProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void listDependencies(HaylenSink /*dependencies*/) {}
    virtual void finalize() {}
    virtual void reload(haylen::io::PackageReaderClient file, const AssetClient::Request& /*request*/) {
        haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file.getObject());
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The asset does not reload.");
    }
    [[nodiscard]] virtual HaylenInstance getValue() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    AssetProvider() = default;

  private:
    static HaylenResult listDependenciesEntry(void* self, HaylenSink dependencies, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetClient::kName, "listDependencies", {}}, [&] { static_cast<AssetProvider*>(self)->listDependencies(dependencies); });
    }

    static HaylenResult finalizeEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetClient::kName, "finalize", {}}, [&] { static_cast<AssetProvider*>(self)->finalize(); });
    }

    static HaylenResult reloadEntry(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AssetClient::kName, "reload", {{request == nullptr ? nullptr : &request->header, HAYLEN_ASSETS_ASSET_REQUEST_TYPE, "haylen.assets.Asset.Request"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file);
            if (request != nullptr && request->header.type == HAYLEN_ASSETS_ASSET_REQUEST_TYPE) {
                static_cast<AssetProvider*>(self)->releaseChain(request->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<AssetProvider*>(self)->getKnownChains(), AssetClient::kName, "reload");
            haylen::core::ContractArguments::requireWhole<haylen::io::PackageReaderClient>(file, AssetClient::kName, "reload", "file");
            const auto requestValue = AssetClient::Request::fromC(*request);
            handed.pass();
            static_cast<AssetProvider*>(self)->reload(haylen::io::PackageReaderClient(file), requestValue);
        });
        // clang-format on
    }

    static HaylenInstance getValueEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, AssetClient::kName, "getValue", {}}, [&]() noexcept { return static_cast<AssetProvider*>(self)->getValue(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<AssetProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenAssetsAssetTable& getTable() noexcept {
        static constexpr HaylenAssetsAssetTable table{.listDependencies = &AssetProvider::listDependenciesEntry, .finalize = &AssetProvider::finalizeEntry, .reload = &AssetProvider::reloadEntry, .getValue = &AssetProvider::getValueEntry, .release = &AssetProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::assets
