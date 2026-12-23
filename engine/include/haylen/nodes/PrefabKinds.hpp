#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/nodes/PrefabContent.hpp"

namespace haylen::nodes {

// The kinds of assets that the key `prefab` of a description names, by their asset types, such as `prefab` for the `.prefab` files and `model3d` for the models. The nodes plugin holds the kinds of the engine, where a plugin adds the asset types that it builds nodes from.
class PrefabKinds final {
  public:
    struct Kind {
        // The asset type whose files the kind builds nodes from.
        std::string assetType{};

        // Checks the `prefabOptions` of an instance and throws `std::invalid_argument` for one that the kind does not take. A kind without it takes none.
        std::function<void(const core::Json& options)> check{};

        // Loads the asset at the path, or finds it in the cache, and returns its content for the options with the asset.
        std::function<PrefabContent::Use(std::string_view path, const core::Json& options)> open{};
    };

    // Adds a kind until the owner ends or the connection is disconnected. The kind of an asset type added last answers. Throws `std::invalid_argument` for a kind without an asset type or without `open`.
    core::Connection add(Kind kind, core::Lifetime owner = {});

    // The assets that the instances name, which the nodes plugin gives the kinds as it starts.
    void setAssets(const assets::Manager* value) noexcept {
        manager = value;
    }

    // Returns the asset that an instance names, to load before the asset that holds the instance. Throws `std::invalid_argument` for a path that no kind builds nodes from.
    [[nodiscard]] assets::Manager::Dependency getDependency(std::string_view path) const;

    // Returns the content that an instance names with its asset. Throws `std::invalid_argument` for a path that no kind builds nodes from and for options that its kind refuses, and `assets::LoadError` for an asset that does not load.
    [[nodiscard]] PrefabContent::Use open(std::string_view path, const core::Json& options) const;

  private:
    class Entry final : public core::Connection::Link {
      public:
        Entry(Kind added, core::Lifetime until) : kind(std::move(added)), owner(std::move(until)) {}

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

        Kind kind;

      private:
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;
    };

    // Returns the kind of the asset at the path, which holds the kind while it loads.
    [[nodiscard]] std::shared_ptr<const Entry> find(std::string_view path) const;

    const assets::Manager* manager = nullptr;
    std::vector<std::shared_ptr<Entry>> entries;
};

} // namespace haylen::nodes
