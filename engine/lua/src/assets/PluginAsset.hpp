#pragma once

#include <memory>
#include <string>
#include <utility>

#include "assets/Asset.hpp"
#include "haylen/assets/ContractAsset.hpp"

struct lua_State;

namespace haylen::lua::assets {

// The asset of a type that a plugin adds through the contract, as scripts hold it, whose value is the object of the type registry that the plugin made of the file.
class PluginAsset final : public Asset {
  public:
    explicit PluginAsset(std::shared_ptr<haylen::assets::ContractAsset> held) noexcept : asset(std::move(held)) {}

    [[nodiscard]] const std::string& getType() const noexcept override {
        return asset->getType();
    }
    [[nodiscard]] const std::string& getPath() const noexcept override {
        return asset->getPath();
    }

    void pushValue(lua_State* L) const override;
    [[nodiscard]] const void* getIdentity() const noexcept override {
        return asset.get();
    }

  private:
    std::shared_ptr<haylen::assets::ContractAsset> asset;
};

} // namespace haylen::lua::assets
