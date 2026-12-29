#include "haylen/debug/ObjectCounter.hpp"

#include <algorithm>
#include <memory>
#include <mutex>
#include <utility>

namespace haylen::debug {

struct ObjectCounter::Registry {
    std::mutex mutex;
    std::vector<ObjectCounter*> counters;
    std::shared_ptr<const std::vector<std::shared_ptr<ObserverEntry>>> observers = std::make_shared<const std::vector<std::shared_ptr<ObserverEntry>>>();
};

// An observer and the link of its connection. Its mutex is held while it runs, by a thread that may count more objects inside it.
struct ObjectCounter::ObserverEntry final : core::Connection::Link {
    explicit ObserverEntry(Observer value) : observer(std::move(value)) {}

    void disconnect() override;

    [[nodiscard]] bool isConnected() const noexcept override {
        return connected;
    }

    void setBlocked(bool value) override {
        blocked = value;
    }

    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

    std::recursive_mutex mutex;
    Observer observer;
    std::atomic<bool> connected{true};
    std::atomic<bool> blocked{false};
};

std::atomic<bool> ObjectCounter::observed{false};
std::atomic<std::int64_t> ObjectCounter::total{0};

// The registry is never destroyed, so it outlives every counter, and an `exit()` on another thread, which runs the destructors of static objects, leaves it to the threads that still count.
ObjectCounter::Registry& ObjectCounter::getRegistry() {
    static Registry& registry = *new Registry();
    return registry;
}

// The registry keeps its counters in order of name, so a reader lists them without sorting.
ObjectCounter::ObjectCounter(std::string_view counterName, Kind counterKind) : name(counterName), kind(counterKind) {
    Registry& registry = getRegistry();
    const std::scoped_lock lock(registry.mutex);
    const auto place = std::ranges::upper_bound(registry.counters, name, {}, &ObjectCounter::name);
    registry.counters.insert(place, this);
}

ObjectCounter::~ObjectCounter() {
    Registry& registry = getRegistry();
    const std::scoped_lock lock(registry.mutex);
    std::erase(registry.counters, this);
}

void ObjectCounter::add(std::size_t count) noexcept {
    created.fetch_add(count, std::memory_order_relaxed);

    if (isObserved()) {
        notify(true, count);
    }
}

void ObjectCounter::remove(std::size_t count) noexcept {
    destroyed.fetch_add(count, std::memory_order_relaxed);

    if (isObserved()) {
        notify(false, count);
    }
}

void ObjectCounter::addBytes(std::int64_t delta) noexcept {
    bytes.fetch_add(delta, std::memory_order_relaxed);
    total.fetch_add(delta, std::memory_order_relaxed);
}

ObjectCounter::Snapshot ObjectCounter::getSnapshot() const {
    Snapshot snapshot;
    readSnapshot(snapshot);
    return snapshot;
}

void ObjectCounter::readSnapshot(Snapshot& snapshot) const {
    const std::uint64_t made = created.load(std::memory_order_relaxed);
    const std::uint64_t gone = destroyed.load(std::memory_order_relaxed);
    snapshot.name = name;
    snapshot.kind = kind;
    snapshot.created = made;
    snapshot.destroyed = gone;
    snapshot.alive = made > gone ? made - gone : 0;
    snapshot.bytes = bytes.load(std::memory_order_relaxed);
}

void ObjectCounter::readAll(std::vector<Snapshot>& snapshots) {
    Registry& registry = getRegistry();
    const std::scoped_lock lock(registry.mutex);
    snapshots.resize(registry.counters.size());
    for (std::size_t index = 0; index < registry.counters.size(); ++index) {
        registry.counters[index]->readSnapshot(snapshots[index]);
    }
}

std::optional<ObjectCounter::Snapshot> ObjectCounter::find(std::string_view counterName) {
    Registry& registry = getRegistry();
    const std::scoped_lock lock(registry.mutex);
    const auto found = std::ranges::find(registry.counters, counterName, &ObjectCounter::name);
    return found != registry.counters.end() ? std::optional<Snapshot>((*found)->getSnapshot()) : std::nullopt;
}

// The list of observers never changes once a thread may read it, so a change replaces it.
core::Connection ObjectCounter::addObserver(Observer value) {
    const auto entry = std::make_shared<ObserverEntry>(std::move(value));
    Registry& registry = getRegistry();
    const std::scoped_lock lock(registry.mutex);
    auto next = std::make_shared<std::vector<std::shared_ptr<ObserverEntry>>>(*registry.observers);
    next->push_back(entry);
    registry.observers = std::move(next);
    observed.store(true, std::memory_order_relaxed);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

void ObjectCounter::ObserverEntry::disconnect() {
    {
        Registry& registry = getRegistry();
        const std::scoped_lock lock(registry.mutex);
        auto next = std::make_shared<std::vector<std::shared_ptr<ObserverEntry>>>(*registry.observers);
        std::erase_if(*next, [this](const std::shared_ptr<ObserverEntry>& entry) { return entry.get() == this; });
        observed.store(!next->empty(), std::memory_order_relaxed);
        registry.observers = std::move(next);
    }

    const std::scoped_lock running(mutex);
    connected = false;
}

// The observers run outside the lock of the registry, so they may create and destroy counted objects themselves.
void ObjectCounter::notify(bool wasCreated, std::size_t count) const {
    std::shared_ptr<const std::vector<std::shared_ptr<ObserverEntry>>> observers;
    {
        Registry& registry = getRegistry();
        const std::scoped_lock lock(registry.mutex);
        observers = registry.observers;
    }

    for (const std::shared_ptr<ObserverEntry>& entry : *observers) {
        const std::scoped_lock running(entry->mutex);
        if (entry->connected && !entry->blocked) {
            entry->observer(name, wasCreated, count);
        }
    }
}

} // namespace haylen::debug
