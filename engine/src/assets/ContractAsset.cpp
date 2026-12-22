#include "haylen/assets/ContractAsset.hpp"

#include <utility>

namespace haylen::assets {

ContractAsset::ContractAsset(AssetClient asset, std::string assetType, std::string assetPath) noexcept : client(asset), type(std::move(assetType)), path(std::move(assetPath)) {}

ContractAsset::~ContractAsset() {
    client.release();
}

} // namespace haylen::assets
