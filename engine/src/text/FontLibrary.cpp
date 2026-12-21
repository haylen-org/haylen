#include "haylen/text/FontLibrary.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace haylen::text {

void FontLibrary::setBuiltInFonts(std::shared_ptr<Font> regular, std::shared_ptr<Font> monospace) {
    systemFonts = std::make_shared<SystemFonts>();
    defaultFont = std::move(regular);
    monospaceFont = std::move(monospace);
    defaultFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = defaultFont, .mono = monospaceFont, .systemFonts = systemFonts});
    monospaceFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = monospaceFont, .systemFonts = systemFonts});
    ++revision;
}

void FontLibrary::clear() {
    entries.clear();
    defaultFamily.reset();
    monospaceFamily.reset();
    defaultFont.reset();
    monospaceFont.reset();
    systemFonts.reset();
    ++revision;
}

core::Connection FontLibrary::addFamily(std::string name, std::shared_ptr<FontFamily> family, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A font family needs a name.");
    }

    if (!family || !family->getFaces().regular) {
        throw std::invalid_argument("The font family \"" + name + "\" needs a regular face.");
    }

    auto entry = std::make_shared<Entry>();
    entry->library = this;
    entry->name = std::move(name);
    entry->family = std::move(family);
    entry->owner = std::move(owner);
    entries.push_back(entry);
    ++revision;
    return core::Connection(entry);
}

std::shared_ptr<FontFamily> FontLibrary::findFamily(std::string_view name) {
    removeEnded();
    for (std::size_t index = entries.size(); index > 0; --index) {
        const Entry& entry = *entries[index - 1];
        if (entry.name == name && !entry.isBlocked()) {
            return entry.family;
        }
    }

    if (name == kDefaultName) {
        return defaultFamily;
    }

    if (name == kMonospaceName) {
        return monospaceFamily;
    }

    return nullptr;
}

std::vector<std::string> FontLibrary::getFamilyNames() {
    removeEnded();
    std::vector<std::string> names{std::string(kDefaultName), std::string(kMonospaceName)};
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (std::ranges::find(names, entry->name) == names.end()) {
            names.push_back(entry->name);
        }
    }

    return names;
}

std::uint64_t FontLibrary::getRevision() {
    removeEnded();
    return revision;
}

void FontLibrary::Entry::disconnect() {
    if (connected) {
        connected = false;
        ++library->revision;
    }
}

void FontLibrary::Entry::setBlocked(bool value) {
    if (blocked != value) {
        blocked = value;
        ++library->revision;
    }
}

// A disconnected family counted its revision as it disconnected, and a family whose owner ended counts it here.
void FontLibrary::removeEnded() {
    const std::size_t ended = static_cast<std::size_t>(std::ranges::count_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->connected && entry->owner.isEnded(); }));
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected(); });
    revision += ended;
}

} // namespace haylen::text
