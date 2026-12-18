#include "haylen/platform/Displays.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/EventBus.hpp"
#include "platform/ContractAnswers.hpp"
#include "platform/ContractDisplays.hpp"

namespace haylen::platform {

std::vector<Displays::Provided>& Displays::provided = *new std::vector<Displays::Provided>();
std::vector<Event>& Displays::news = *new std::vector<Event>();
Displays* Displays::running = nullptr;

// The news that came while no engine ran are old, since a new engine reads every display as it starts.
Displays::Displays(SystemDisplaysClient source, core::EventBus& bus) : system(source), events(bus), displays(read()), windowDisplay(source.getWindowDisplayId()), unlisted(source.hasUnlistedDisplays()) {
    news.clear();
    running = this;
}

Displays::~Displays() {
    if (running == this) {
        running = nullptr;
    }
}

std::vector<Display> Displays::read() const {
    std::vector<Display> all = ContractDisplays::read(system);
    for (const Provided& entry : provided) {
        all.push_back(entry.display);
    }

    return all;
}

void Displays::add(Display display, const gpu::Surface& surface) {
    if (display.plugin.empty()) {
        throw std::invalid_argument("A display that a plugin provides needs the id of its plugin.");
    }

    if (!display.id.starts_with(display.plugin + ".")) {
        throw std::invalid_argument("The display \"" + display.id + "\" of the plugin \"" + display.plugin + "\" needs an id that starts with \"" + display.plugin + ".\".");
    }

    const bool taken = findProvided(display.id) != nullptr || (running != nullptr && running->find(display.id) != nullptr);
    if (taken) {
        throw std::invalid_argument("The display \"" + display.id + "\" exists already, so a plugin provides it once.");
    }

    display.origin = Display::Origin::Plugin;
    display.primary = false;
    provided.push_back({.display = std::move(display), .surface = surface});
    announce();
}

void Displays::update(Display display, const gpu::Surface::Size& size) {
    const auto found = std::ranges::find(provided, display.id, [](const Provided& entry) { return entry.display.id; });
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

void Displays::remove(std::string_view id) {
    const auto removed = std::erase_if(provided, [id](const Provided& entry) { return entry.display.id == id; });
    if (removed > 0) {
        announce();
    }
}

void Displays::setForeground(std::string_view id, bool value) {
    const auto found = std::ranges::find(provided, id, [](const Provided& entry) { return std::string_view(entry.display.id); });
    if (found == provided.end() || found->foreground == value) {
        return;
    }

    found->foreground = value;
    announce();
}

// Input that comes while no engine runs reaches no app, as the input of a window that no app shows.
void Displays::postInput(std::string_view id, Event event) {
    if (running == nullptr || findProvided(id) == nullptr) {
        return;
    }

    event.display = std::string(id);
    news.push_back(std::move(event));
}

const Displays::Provided* Displays::findProvided(std::string_view id) noexcept {
    const auto found = std::ranges::find(provided, id, [](const Provided& entry) { return std::string_view(entry.display.id); });
    return found != provided.end() ? &*found : nullptr;
}

bool Displays::hasForegroundProvided() noexcept {
    return std::ranges::any_of(provided, &Provided::foreground);
}

void Displays::announce() {
    if (running == nullptr) {
        return;
    }

    const bool queued = std::ranges::any_of(news, [](const Event& event) { return event.type == Event::Type::DisplaysChanged; });
    if (!queued) {
        news.push_back({.type = Event::Type::DisplaysChanged});
    }
}

void Displays::takeNews(std::vector<Event>& taken) {
    taken.insert(taken.end(), std::make_move_iterator(news.begin()), std::make_move_iterator(news.end()));
    news.clear();
}

std::span<const Display> Displays::getAll() const noexcept {
    return displays;
}

const Display* Displays::find(std::string_view id) const noexcept {
    const auto found = std::ranges::find(displays, id, &Display::id);
    return found != displays.end() ? &*found : nullptr;
}

const Display& Displays::getPrimary() const noexcept {
    const auto primary = std::ranges::find_if(displays, &Display::primary);
    return primary != displays.end() ? *primary : displays.front();
}

const Display& Displays::getWindowDisplay() const noexcept {
    const Display* found = find(windowDisplay);
    return found != nullptr ? *found : getPrimary();
}

void Displays::requestEveryScreen(std::function<void(SystemAnswer answer)> callback) {
    system.requestEveryScreen(ContractAnswers::make(std::move(callback)));
}

void Displays::refresh() {
    const std::vector<Display> previous = std::exchange(displays, read());
    unlisted = system.hasUnlistedDisplays();
    for (const Display& display : previous) {
        if (find(display.id) == nullptr) {
            events.emit(DisplayDisconnected{.display = display.id, .name = display.name});
        }
    }

    for (const Display& display : displays) {
        const auto known = std::ranges::find(previous, display.id, &Display::id);
        if (known == previous.end()) {
            events.emit(DisplayConnected{.display = display.id, .name = display.name});
        } else if (*known != display) {
            events.emit(DisplayChanged{.display = display.id, .name = display.name});
        }
    }

    refreshWindowDisplay();
}

void Displays::refreshWindowDisplay() {
    std::string display(system.getWindowDisplayId());
    if (display != windowDisplay) {
        windowDisplay = std::move(display);
        events.emit(WindowDisplayChanged{.display = windowDisplay});
    }
}

void Displays::registerEvents(core::TypeRegistry& types) {
    types.add<DisplayConnected>();
    types.add<DisplayDisconnected>();
    types.add<DisplayChanged>();
    types.add<WindowDisplayChanged>();
}

} // namespace haylen::platform
