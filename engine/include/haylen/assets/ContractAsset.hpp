#pragma once

#include <string>

#include "haylen/assets/AssetClient.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::assets {

// An asset of a type that a plugin adds through `haylen.assets.Types`, which every load of such a type hands out as `std::shared_ptr<ContractAsset>`, such as `manager.load<std::shared_ptr<assets::ContractAsset>>("audio-sofa.hrtfSet", "voices/head.sofa")`. It lets the asset of the plugin go once nothing holds it, on whatever thread its last holder lets go.
class ContractAsset final {
  public:
    ContractAsset(AssetClient asset, std::string assetType, std::string assetPath) noexcept;
    ~ContractAsset();

    ContractAsset(const ContractAsset&) = delete;
    ContractAsset& operator=(const ContractAsset&) = delete;

    [[nodiscard]] const std::string& getType() const noexcept {
        return type;
    }
    [[nodiscard]] const std::string& getPath() const noexcept {
        return path;
    }
    [[nodiscard]] AssetClient getClient() const noexcept {
        return client;
    }

    // The value of the asset, an object of a type that its plugin added to the type registry, which stays usable while the asset lives.
    [[nodiscard]] HaylenInstance getValue() const noexcept {
        return client.getValue();
    }

  private:
    AssetClient client;
    std::string type;
    std::string path;
};

} // namespace haylen::assets
