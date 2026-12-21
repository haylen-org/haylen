#include "haylen/ui/LanguageProviders.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/ui/LanguageProvider.hpp"

namespace haylen::ui {

void LanguageProviders::Added::setBlocked(bool) {
    throw std::logic_error("A language provider cannot be blocked. Disconnect it to remove it.");
}

core::Connection LanguageProviders::add(std::string language, std::shared_ptr<LanguageProvider> provider, core::Lifetime owner) {
    if (provider == nullptr) {
        throw std::invalid_argument("A language provider needs the object that answers its requests.");
    }

    if (language.empty()) {
        throw std::invalid_argument("A language provider needs the name of its language, such as \"lua\".");
    }

    auto added = std::make_shared<Added>();
    added->owner = std::move(owner);
    entries.push_back({.language = std::move(language), .provider = std::move(provider), .added = added});
    return core::Connection(added);
}

std::shared_ptr<LanguageProvider> LanguageProviders::find(std::string_view language) {
    std::erase_if(entries, [](const Entry& entry) { return !entry.added->isConnected(); });
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
        if (entry->language == language) {
            return entry->provider;
        }
    }

    return nullptr;
}

} // namespace haylen::ui
