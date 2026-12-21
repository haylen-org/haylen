#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::ui {

class LanguageProvider;

// The providers of the language services of code editors, each for a language that the editors name, such as `lua`. The provider added last for a language answers its editors, so a plugin covers a provider of the app, and the one before it answers again once it ends.
class LanguageProviders final {
  public:
    // Adds a provider until the connection is disconnected or its owner ends. Throws `std::invalid_argument` for a missing provider or an empty language.
    [[nodiscard]] core::Connection add(std::string language, std::shared_ptr<LanguageProvider> provider, core::Lifetime owner);

    // The provider that answers a language, or nothing.
    [[nodiscard]] std::shared_ptr<LanguageProvider> find(std::string_view language);

  private:
    struct Added final : core::Connection::Link {
        core::Lifetime owner;
        bool connected = true;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }
    };

    struct Entry {
        std::string language;
        std::shared_ptr<LanguageProvider> provider;
        std::shared_ptr<Added> added;
    };

    std::vector<Entry> entries;
};

} // namespace haylen::ui
