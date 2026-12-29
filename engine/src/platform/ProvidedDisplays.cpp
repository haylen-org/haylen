#include "platform/ProvidedDisplays.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::platform {

void ProvidedDisplays::attach(const Displays& value) noexcept {
    news.clear();
    running = &value;
    listWaiting();
}

void ProvidedDisplays::detach(const Displays& value) noexcept {
    if (running == &value) {
        running = nullptr;
    }
}

void ProvidedDisplays::add(Display display, const gpu::Surface& surface) {
    if (display.plugin.empty()) {
        throw std::invalid_argument("A display that a plugin provides needs the id of its plugin.");
    }

    if (!display.id.starts_with(display.plugin + ".")) {
        throw std::invalid_argument("The display \"" + display.id + "\" of the plugin \"" + display.plugin + "\" needs an id that starts with \"" + display.plugin + ".\".");
    }

    const Display* listed = running != nullptr ? running->find(display.id) : nullptr;
    if (find(display.id) != nullptr || (listed != nullptr && listed->origin == Display::Origin::System)) {
        throw std::invalid_argument("The display \"" + display.id + "\" exists already, so a plugin provides it once.");
    }

    display.origin = Display::Origin::Plugin;
    display.primary = false;
    provided.push_back({.display = std::move(display), .surface = surface, .waiting = listed != nullptr});
    announce();
}

HaylenHandle ProvidedDisplays::add(Display display, const gpu::Surface& surface, const core::Lifetime& owner) {
    const std::string id = display.id;
    add(std::move(display), surface);
    return owned.add(id, owner);
}

const std::string* ProvidedDisplays::findId(HaylenHandle handle) const noexcept {
    return owned.find(handle);
}

void ProvidedDisplays::remove(HaylenHandle handle) {
    owned.remove(handle, "The display");
}

void ProvidedDisplays::update(Display display, const gpu::Surface::Size& size) {
    const auto found = std::ranges::find(provided, display.id, [](const Displays::Provided& entry) { return entry.display.id; });
    if (found == provided.end()) {
        throw std::invalid_argument("No plugin provides the display \"" + display.id + "\", so it does not change.");
    }

    display.origin = Display::Origin::Plugin;
    display.plugin = found->display.plugin;
    display.primary = false;
    found->display = std::move(display);
    found->surface.size = size;
    announce();
}

void ProvidedDisplays::remove(std::string_view id) {
    const auto removed = std::erase_if(provided, [id](const Displays::Provided& entry) { return entry.display.id == id; });
    if (removed > 0) {
        announce();
    }
}

void ProvidedDisplays::setForeground(std::string_view id, bool value) {
    const auto found = std::ranges::find(provided, id, [](const Displays::Provided& entry) { return std::string_view(entry.display.id); });
    if (found == provided.end() || found->foreground == value) {
        return;
    }

    found->foreground = value;
    announce();
}

void ProvidedDisplays::postInput(std::string_view id, Event event) {
    if (running == nullptr || find(id) == nullptr) {
        return;
    }

    event.display = std::string(id);
    news.push_back(std::move(event));
}

const Displays::Provided* ProvidedDisplays::find(std::string_view id) const noexcept {
    const auto found = std::ranges::find(provided, id, [](const Displays::Provided& entry) { return std::string_view(entry.display.id); });
    return found != provided.end() ? &*found : nullptr;
}

bool ProvidedDisplays::hasForeground() const noexcept {
    return std::ranges::any_of(provided, &Displays::Provided::foreground);
}

void ProvidedDisplays::announce() {
    if (running == nullptr) {
        return;
    }

    const bool queued = std::ranges::any_of(news, [](const Event& event) { return event.type == Event::Type::DisplaysChanged; });
    if (!queued) {
        news.push_back({.type = Event::Type::DisplaysChanged});
    }
}

void ProvidedDisplays::listWaiting() {
    bool joined = false;
    for (Displays::Provided& entry : provided) {
        joined = std::exchange(entry.waiting, false) || joined;
    }

    if (joined) {
        announce();
    }
}

void ProvidedDisplays::takeNews(std::vector<Event>& taken) {
    taken.insert(taken.end(), std::make_move_iterator(news.begin()), std::make_move_iterator(news.end()));
    news.clear();
}

} // namespace haylen::platform
