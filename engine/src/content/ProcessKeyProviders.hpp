#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <vector>

#include "haylen/content/KeyProvider.hpp"

namespace haylen::content {

class CompositeKeyProvider;

// The providers of content keys that plugins of the process add through `haylen.content.KeyProviders`, which every protected release of the process asks after the keys of its bootstrap, in the order they were added. Every thread asks them while the frame thread adds and removes them, and each question sees the providers of the moment it began.
class ProcessKeyProviders final : public KeyProvider {
  public:
    // The providers of the process, which outlive every release that asks them.
    [[nodiscard]] static const std::shared_ptr<ProcessKeyProviders>& getShared();

    void add(std::shared_ptr<const KeyProvider> provider);

    // Removes the provider, which goes once no question holds it anymore.
    void remove(const KeyProvider& provider);

    [[nodiscard]] std::vector<KeyId> getKeyIds() const override;
    [[nodiscard]] bool getKey(const KeyId& id, Key& target) const override;
    void requestKey(const KeyId& id, std::function<void(bool)> done) const override;

  private:
    [[nodiscard]] std::shared_ptr<const CompositeKeyProvider> getCurrent() const;

    mutable std::mutex mutex;
    std::vector<std::shared_ptr<const KeyProvider>> providers;
};

} // namespace haylen::content
