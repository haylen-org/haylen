#include "haylen/input/Filters.hpp"

#include <algorithm>

namespace haylen::input {

core::Connection Filters::add(Filter filter, core::Lifetime owner) {
    auto entry = std::make_shared<Entry>();
    entry->filter = std::move(filter);
    entry->owner = std::move(owner);
    entries.push_back(entry);
    return core::Connection(entry);
}

// An input without filters and without held presses passes as it is, so the filters cost nothing while no plugin adds one.
const platform::Event* Filters::apply(const platform::Event& event) {
    prune();
    switch (event.type) {
    case platform::Event::Type::KeyDown:
    case platform::Event::Type::KeyUp:
        return applyKey(event);
    case platform::Event::Type::MouseDown:
    case platform::Event::Type::MouseUp:
    case platform::Event::Type::MouseMove:
        return applyMouse(event);
    case platform::Event::Type::TouchBegan:
    case platform::Event::Type::TouchMoved:
    case platform::Event::Type::TouchEnded:
    case platform::Event::Type::TouchCancelled:
        return applyTouches(event);
    case platform::Event::Type::Character:
    case platform::Event::Type::MouseScroll:
    case platform::Event::Type::MouseEnter:
    case platform::Event::Type::MouseLeave:
    case platform::Event::Type::Rotary:
        return offer(event) ? nullptr : &event;
    default:
        return &event;
    }
}

std::exception_ptr Filters::takeFailure() noexcept {
    return std::exchange(failure, nullptr);
}

void Filters::releaseAll() noexcept {
    keyHolders.fill(nullptr);
    buttonHolders.fill(nullptr);
    touchHolders.clear();
}

void Filters::clear() noexcept {
    releaseAll();
    entries.clear();
}

// A new press goes to the first filter that takes it, and its repeats and its release follow it, while the release of a press that the app holds reaches the app without asking the filters.
const platform::Event* Filters::applyKey(const platform::Event& event) {
    const auto index = static_cast<std::size_t>(event.key);
    if (index >= keyHolders.size()) {
        return offer(event) ? nullptr : &event;
    }

    Holder& holder = keyHolders[index];
    if (holder) {
        const Holder taken = event.type == platform::Event::Type::KeyUp ? std::exchange(holder, nullptr) : holder;
        hand(taken, event);
        return nullptr;
    }

    if (event.type == platform::Event::Type::KeyUp || event.repeat) {
        return &event;
    }

    holder = offer(event);
    return holder ? nullptr : &event;
}

// A filter that holds a mouse button also receives the moves of the mouse until it lets the button go, as a drag does. Moves without a held button go to the first filter that takes them.
const platform::Event* Filters::applyMouse(const platform::Event& event) {
    if (event.type == platform::Event::Type::MouseMove) {
        const auto held = std::ranges::find_if(buttonHolders, [](const Holder& holder) { return holder != nullptr; });
        if (held != buttonHolders.end()) {
            hand(*held, event);
            return nullptr;
        }

        return offer(event) ? nullptr : &event;
    }

    const auto index = static_cast<std::size_t>(event.mouseButton);
    if (index >= buttonHolders.size()) {
        return &event;
    }

    Holder& holder = buttonHolders[index];
    if (event.type == platform::Event::Type::MouseUp) {
        if (!holder) {
            return &event;
        }

        hand(std::exchange(holder, nullptr), event);
        return nullptr;
    }

    holder = offer(event);
    return holder ? nullptr : &event;
}

// Each finger that touches the screen goes to the first filter that takes it, and the changes of a held finger reach its filter alone. The app receives the input without the fingers that filters hold, and nothing when no finger of its own changed.
const platform::Event* Filters::applyTouches(const platform::Event& event) {
    if (entries.empty() && touchHolders.empty()) {
        return &event;
    }

    const bool lifting = event.type == platform::Event::Type::TouchEnded || event.type == platform::Event::Type::TouchCancelled;
    passed = event;
    passed.touchCount = 0;
    bool changed = false;
    for (std::size_t index = 0; index < event.touchCount; ++index) {
        const platform::TouchPoint& point = event.touches[index];
        if (Holder* holder = findTouchHolder(point.id)) {
            if (point.changed) {
                const Holder taken = *holder;
                if (lifting) {
                    releaseTouch(point.id);
                }

                hand(taken, single(event, point));
            }

            continue;
        }

        if (point.changed && event.type == platform::Event::Type::TouchBegan) {
            if (Holder taker = offer(single(event, point))) {
                touchHolders.emplace_back(point.id, std::move(taker));
                continue;
            }
        }

        passed.touches[passed.touchCount++] = point;
        changed = changed || point.changed;
    }

    return changed ? &passed : nullptr;
}

Filters::Holder Filters::offer(const platform::Event& event) {
    const std::size_t count = entries.size();
    for (std::size_t index = 0; index < count; ++index) {
        const Holder entry = entries[index];
        if (entry->isConnected() && !entry->blocked && call(*entry, event)) {
            return entry;
        }
    }

    return nullptr;
}

// The filter that holds a press hears the rest of it while it is there, and the rest of the press of a removed filter goes nowhere.
void Filters::hand(const Holder& holder, const platform::Event& event) {
    if (holder->isConnected() && !holder->blocked) {
        static_cast<void>(call(*holder, event));
    }
}

bool Filters::call(Entry& entry, const platform::Event& event) {
    bool taken = false;
    try {
        taken = entry.filter(event);
    } catch (...) {
        if (!failure) {
            failure = std::current_exception();
        }
    }

    return taken;
}

Filters::Holder* Filters::findTouchHolder(std::uint64_t id) noexcept {
    const auto found = std::ranges::find(touchHolders, id, &std::pair<std::uint64_t, Holder>::first);
    return found != touchHolders.end() ? &found->second : nullptr;
}

void Filters::releaseTouch(std::uint64_t id) noexcept {
    std::erase_if(touchHolders, [id](const std::pair<std::uint64_t, Holder>& holder) { return holder.first == id; });
}

const platform::Event& Filters::single(const platform::Event& event, const platform::TouchPoint& point) {
    oneTouch = event;
    oneTouch.touches[0] = point;
    oneTouch.touchCount = 1;
    return oneTouch;
}

// The filters that ended leave before an input is filtered, never while the list is walked.
void Filters::prune() {
    std::erase_if(entries, [](const Holder& entry) { return !entry->isConnected(); });
}

} // namespace haylen::input
