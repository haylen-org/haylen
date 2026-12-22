#include "haylen/core/Applications.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/Application.hpp"

namespace haylen::core {

void Applications::Added::setBlocked(bool) {
    throw std::logic_error("A kind of apps cannot be blocked. Disconnect it to remove it.");
}

bool Applications::isName(std::string_view kind) noexcept {
    if (kind.empty() || kind.front() < 'a' || kind.front() > 'z') {
        return false;
    }

    return std::ranges::all_of(kind, [](char letter) { return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9'); });
}

Connection Applications::add(std::string kind, Factory factory, Lifetime owner) {
    if (!factory) {
        throw std::invalid_argument("The kind \"" + kind + "\" of apps needs the function that makes the application of each app.");
    }

    if (!isName(kind)) {
        throw std::invalid_argument("The kind \"" + kind + "\" of apps is no name of lowercase letters and digits that starts with a letter, such as \"csharp\".");
    }

    if (kind == kLua || kind == kCpp) {
        throw std::invalid_argument("The kind \"" + kind + "\" of apps belongs to the program of the process, which makes its application itself.");
    }

    if (find(kind) != nullptr) {
        throw std::invalid_argument("Another language runtime added the kind \"" + kind + "\" of apps already.");
    }

    auto added = std::make_shared<Added>();
    added->owner = std::move(owner);
    entries.push_back({.kind = std::move(kind), .factory = std::move(factory), .added = added});
    return Connection(added);
}

bool Applications::has(std::string_view kind) {
    return find(kind) != nullptr;
}

std::unique_ptr<Application> Applications::create(std::string_view kind) {
    const Entry* entry = find(kind);
    if (entry == nullptr) {
        throw std::runtime_error("The app is of the kind \"" + std::string(kind) + "\", which no language runtime of this program runs. Add the plugin of the runtime to the app.");
    }

    return entry->factory();
}

const Applications::Entry* Applications::find(std::string_view kind) {
    std::erase_if(entries, [](const Entry& entry) { return !entry.added->isConnected(); });
    const auto found = std::ranges::find(entries, kind, &Entry::kind);
    return found == entries.end() ? nullptr : &*found;
}

} // namespace haylen::core
