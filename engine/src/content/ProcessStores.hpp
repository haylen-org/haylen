#pragma once

#include <memory>
#include <mutex>
#include <string_view>
#include <vector>

#include "haylen/content/StoreClient.hpp"
#include "haylen/content/StoreFiles.hpp"

namespace haylen::content {

// The local content stores that plugins of the process add through `haylen.content.Stores`, whose last one added opens the content store of every protected release that the process opens, in the place of the store of the platform. The frame thread adds and removes them, and each release that opens takes the store of the moment it opens.
class ProcessStores final {
  public:
    // The store of a plugin, which it releases once nothing holds it.
    class Store final {
      public:
        explicit Store(StoreClient store) noexcept : client(store) {}
        ~Store() {
            client.release();
        }

        Store(const Store&) = delete;
        Store& operator=(const Store&) = delete;

        [[nodiscard]] const StoreClient& getClient() const noexcept {
            return client;
        }

      private:
        StoreClient client;
    };

    // The stores of the process, which outlive every release that opens through them.
    [[nodiscard]] static ProcessStores& getShared();

    // Adds the store of a plugin, which the process releases once it was removed and no release opens through it.
    [[nodiscard]] std::shared_ptr<const Store> add(StoreClient store);
    void remove(const Store& store);

    // Opens the files of the content store of the app through the last store added, or returns nothing when no plugin added one. Throws `Error` with the reason when the store of the plugin refuses.
    [[nodiscard]] std::unique_ptr<StoreFiles> open(std::string_view identifier) const;

  private:
    mutable std::mutex mutex;
    std::vector<std::shared_ptr<const Store>> stores;
};

} // namespace haylen::content
