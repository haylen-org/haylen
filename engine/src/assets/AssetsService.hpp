#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

#include "core/PendingCallbacks.hpp"
#include "haylen/assets/AssetsProvider.hpp"
#include "haylen/assets/ContractAsset.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::assets {

class Manager;

// The provider of `haylen.assets.Assets`, which loads and holds assets of every type for plugins of any language through the asset manager of an engine, so they share its cache, its delivery of the content and its reloads with the loads of scripts. An asset that a plugin holds leaves once it is released or its owner ends, and every asset leaves with the service.
class AssetsService final : public AssetsProvider {
  public:
    AssetsService(Manager& manager, const core::LifetimesService& owners);

    [[nodiscard]] HaylenHandle load(std::string_view type, std::string_view path, const core::Variant& options, HaylenOwner owner) override;
    void preload(std::string_view type, std::string_view path, const core::Variant& options, HaylenOwner owner, HaylenCallback loaded) override;
    [[nodiscard]] HaylenHandle decode(std::string_view type, std::string_view name, std::span<const std::byte> bytes, const core::Variant& options, HaylenOwner owner) override;
    void release(HaylenHandle asset) override;
    [[nodiscard]] HaylenInstance getValue(HaylenHandle asset) override;
    void defineGroup(std::string_view group, std::span<const HaylenAssetsAssetsGroupEntry> wanted) override;
    void preloadGroup(std::string_view group, HaylenOwner owner, HaylenCallback events) override;
    void unloadGroup(std::string_view group) override;
    void listGroups(HaylenSink groups) override;
    [[nodiscard]] AssetsClient::Group getGroup(std::string_view group) override;
    void listGroupPaths(std::string_view group, HaylenSink paths) override;

  private:
    using Load = Handle<std::shared_ptr<void>>;

    // An asset that a plugin holds, with the asset of a plugin that its type made, or null for one whose type hands out an object of the engine, and with that object where the type registry names it.
    struct Held {
        std::shared_ptr<void> asset;
        const ContractAsset* contract = nullptr;
        std::uint32_t valueType = 0;
        std::shared_ptr<const void> value{};
        std::string type;
        std::string path;
    };

    // What a load asks for once its type is known, and whether the type is one of a plugin.
    struct Asked {
        std::string type;
        std::string path;
        core::Json options;
        bool contract = false;
    };

    // Finds the type of a load, the type of the extension of the file for an empty name, and reads its options. Throws `ContractError` for a type that does not exist or for options that are no map.
    [[nodiscard]] Asked ask(std::string_view type, std::string_view path, const core::Variant& options) const;
    [[nodiscard]] static core::Json readOptions(std::string_view path, const core::Variant& options);

    // Runs a call on a group and answers `notFound` for one that nobody defined and the failure of an entry that no type loads.
    template <typename Call> static auto callGroup(Call&& call);
    [[nodiscard]] AssetsClient::Group describe(const std::string& name) const;
    [[nodiscard]] Load start(const Asked& asked, const core::Lifetime& cancellation);
    [[nodiscard]] Held makeHeld(const Asked& asked, std::shared_ptr<void> asset) const;
    [[nodiscard]] static core::ContractError toContractError(const LoadError& failure);

    // Hands the end of a load in the background to the callback of the plugin, unless its owner ended, which gave the load up.
    void deliver(std::uint64_t id, const Load& done, const std::shared_ptr<core::ContractCallback>& loaded, const core::Lifetime& owner, const Asked& asked);

    Manager& assets;
    const core::LifetimesService& lifetimes;
    core::OwnedEntries<Held> entries;

    // The loads in the background that plugins wait for, which keep each load going until it ends.
    std::unordered_map<std::uint64_t, Load> loading;
    std::uint64_t lastLoad = 0;

    // The callbacks of the preloads of groups, each until its group finished, and the name of the last group that a call returned.
    core::PendingCallbacks preloads;
    std::string named;

    // Ends first as the service goes, so no load that ends after it calls back.
    core::LifetimeSource lifetime;
};

} // namespace haylen::assets
