#pragma once

#include <cstdint>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/AccessibilityElementsProvider.hpp"
#include "haylen/ui/AccessibilityProviderClient.hpp"
#include "haylen/ui/accessibility/AccessibilityProvider.hpp"

namespace haylen::ui {

class AccessibilityTree;
class Context;

// What screen readers read for what a plugin that added its provider through `haylen.ui.AccessibilityProviders` draws, which hands the plugin the actions that screen readers ask of its elements.
class ContractAccessibility final : public AccessibilityProvider {
  public:
    explicit ContractAccessibility(AccessibilityProviderClient providerClient) noexcept : client(providerClient) {}

    void describe(AccessibilityTree& tree, const Context& context) override;
    bool perform(std::uint64_t id, platform::AccessibilityElement::Action action) override;

    // Copies what an element of the contract tells into an element of the engine, whose storage it reuses. Throws `core::ContractError` with `invalid` for a role or a live setting that screen readers do not know.
    static void read(const platform::AccessibilityClient::Element& described, platform::AccessibilityElement& element);

  private:
    // Where the plugin adds its elements while it describes them, into one element whose storage every element reuses.
    class Elements final : public AccessibilityElementsProvider {
      public:
        Elements(AccessibilityTree& target, const Context& owner, platform::AccessibilityElement& storage) noexcept : tree(target), context(owner), element(storage) {}

        void add(const platform::AccessibilityClient::Element& described) override;

      private:
        AccessibilityTree& tree;
        const Context& context;
        platform::AccessibilityElement& element;
    };

    AccessibilityProviderClient client;
    platform::AccessibilityElement element;
};

} // namespace haylen::ui
