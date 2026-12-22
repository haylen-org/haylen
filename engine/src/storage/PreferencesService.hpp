#pragma once

#include <string>
#include <string_view>

#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/PreferencesProvider.hpp"

namespace haylen::storage {

// The provider of `haylen.storage.Preferences`, which hands plugins of every language the preferences that the storage plugin loads and saves, as JSON text.
class PreferencesService final : public PreferencesProvider {
  public:
    // Takes the preferences once the storage plugin loaded them.
    void start(Preferences& loaded) noexcept {
        preferences = &loaded;
    }

    [[nodiscard]] std::string_view get(std::string_view key) override;
    void set(std::string_view key, std::string_view value) override;
    [[nodiscard]] bool remove(std::string_view key) override;
    [[nodiscard]] bool has(std::string_view key) override;
    [[nodiscard]] std::string_view getValues() override;
    void clear() override;
    [[nodiscard]] bool isDirty() noexcept override;
    void save() override;
    void load() override;

  private:
    [[nodiscard]] Preferences& require() const;

    Preferences* preferences = nullptr;

    // The text of the last answer of `get` or `getValues`, which stays valid until the next call.
    std::string answer;
};

} // namespace haylen::storage
