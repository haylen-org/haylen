#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/ui/LanguageProviderClient.hpp"
#include "haylen/ui/LanguageProvidersProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.LanguageProviders`, which adds the language services of a plugin of any language to the language providers of the UI, the same list that C++ adds to. A provider leaves once it is removed or its owner ends.
class LanguageProvidersService final : public LanguageProvidersProvider {
  public:
    explicit LanguageProvidersService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view language, LanguageProviderClient provider, const LanguageProviderClient::Capabilities& capabilities, HaylenOwner owner) override;
    void remove(HaylenHandle provider) override;

  private:
    Ui& ui;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::ui
