#include "haylen/plugins/StoragePlugin.hpp"

#include <exception>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::plugins {

void StoragePlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.storage");
    definition.setName("Storage");
    definition.provide(*this);
    definition.provide(settings);
    definition.require(platform::BackgroundHoldsClient::kName, holdsObject, core::PluginDefinition::Need::Optional);
    definition.require(core::LifetimesClient::kName, lifetimesObject);
}

void StoragePlugin::start(core::Engine& engine) {
    owner = core::LifetimesClient(lifetimesObject).create({});
    saveSlots = std::make_unique<storage::SaveSlots>(engine.getStorage());
    preferences = std::make_unique<storage::Preferences>(engine.getStorage());
    resumeState = std::make_unique<storage::ResumeState>(engine.getStorage());
    navigationState = std::make_unique<storage::ResumeState>(engine.getStorage(), "navigation-state.json");
    available = engine.getStorage().isAvailable();
    if (!available) {
        return;
    }

    try {
        preferences->load();
    } catch (const std::exception& error) {
        core::Log::warning("{} The app starts with default preferences, and the next save replaces the file.", error.what());
    }

    for (storage::ResumeState* state : {resumeState.get(), navigationState.get()}) {
        try {
            state->load();
        } catch (const std::exception& error) {
            core::Log::warning("{}", error.what());
        }
    }

    // The plugin hears the app going to the background after the listeners of the app, so what they changed is saved with the rest, and it hears the app coming back after them too.
    core::EventBus& events = engine.getEvents();
    const core::EventBus::Options last{.priority = core::EventBus::kAfterApp};
    listeners.add(events.on<core::Engine::AppBackground>([this, &engine](const core::Engine::AppBackground&, core::EventBus::Event&) { keepAway(engine); }, last));
    listeners.add(events.on<core::Engine::AppActive>([this](const core::Engine::AppActive&, core::EventBus::Event&) { comeBack(); }, last));
    listeners.add(events.on<core::Engine::AppInactive>([this](const core::Engine::AppInactive&, core::EventBus::Event&) { comeBack(); }, last));
}

storage::UserStorage::Done<std::monostate> StoragePlugin::reporting(std::string_view name) {
    // clang-format off
    return [name](const core::JobSystem::Result<std::monostate>& result) {
        if (!result.isOk()) {
            core::Log::error("The storage could not write {}: {}", name, result.error);
        }
    };
    // clang-format on
}

// The writes join the other operations of the user storage, so each one follows what the app queued before it, and the hold ends in a task of the I/O pool after them, since the system may halt the frames of an app in the background before it answers.
std::shared_ptr<StoragePlugin::AwayWrites> StoragePlugin::writeAway(core::Engine& engine, bool keepResume, bool keepNavigation) {
    auto writes = std::make_shared<AwayWrites>();
    writes->hold(platform::BackgroundHoldsClient(holdsObject), owner, writes);
    if (preferences->isDirty()) {
        writes->add(kPreferences, preferences->saveAsync(reporting(kPreferences)));
    }

    writes->add(kResumeState, keepResume ? resumeState->saveAsync(reporting(kResumeState)) : resumeState->discardAsync(reporting(kResumeState)));
    writes->add(kNavigationState, keepNavigation ? navigationState->saveAsync(reporting(kNavigationState)) : navigationState->discardAsync(reporting(kNavigationState)));

    const std::vector<core::TaskHandle> tasks = writes->getTasks();
    std::ignore = engine.getJobs().schedule([writes] { writes->finish(); }, {.after = tasks, .pool = core::JobSystem::Pool::Io});
    return writes;
}

void StoragePlugin::keepAway(core::Engine& engine) {
    away = true;
    std::ignore = writeAway(engine, true, true);
}

// An app that loses the focus in the foreground never went away, so only a return from the background removes the resume state.
void StoragePlugin::comeBack() {
    if (!away) {
        return;
    }

    away = false;
    std::ignore = resumeState->discardAsync(reporting(kResumeState));
    std::ignore = navigationState->discardAsync(reporting(kNavigationState));
}

// The user storage ends with the engine, so the stop waits for every operation that the app queued and for the last writes, and then ends their hold, since the job system may drop the task that would end it, and the owner of the holds. The state of the navigation outlives a restart, such as one after a change of the code, and a normal stop drops it.
void StoragePlugin::stop(core::Engine& engine) {
    listeners.clear();
    std::shared_ptr<AwayWrites> writes;
    if (preferences && available) {
        writes = writeAway(engine, false, engine.isRestartRequested());
    }

    const std::exception_ptr failure = engine.getStorage().drain();
    if (writes) {
        writes->finish();
    }

    core::LifetimesClient(lifetimesObject).end(std::exchange(owner, 0));

    if (failure) {
        std::rethrow_exception(failure);
    }
}

storage::SaveSlots& StoragePlugin::getSaveSlots() {
    if (!saveSlots) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *saveSlots;
}

storage::Preferences& StoragePlugin::getPreferences() {
    if (!preferences) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *preferences;
}

storage::ResumeState& StoragePlugin::getResumeState() {
    if (!resumeState) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *resumeState;
}

storage::ResumeState& StoragePlugin::getNavigationState() {
    if (!navigationState) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *navigationState;
}

// The expiry keeps only a weak reference, so the writes go once the hold ended, whenever the provider lets the expiry go.
void StoragePlugin::AwayWrites::hold(platform::BackgroundHoldsClient holds, HaylenOwner holder, const std::shared_ptr<AwayWrites>& self) {
    if (!holds.isPresent()) {
        return;
    }

    // clang-format off
    const HaylenCallback expired = core::ContractCallback::make<platform::BackgroundHoldsClient::Expired>([weak = std::weak_ptr<AwayWrites>(self)](const platform::BackgroundHoldsClient::Expired&) {
        if (const std::shared_ptr<AwayWrites> pending = weak.lock()) {
            pending->expire();
        }
    });
    // clang-format on

    try {
        const platform::BackgroundHoldClient granted = holds.hold(expired, {.owner = holder, .reason = kHoldReason});
        const std::scoped_lock lock(mutex);
        held = granted;
    } catch (const core::ContractError& error) {
        core::Log::warning("The system gave the app no time in the background, so the writes of the storage may halt with it until it comes back. {}", error.what());
    }
}

void StoragePlugin::AwayWrites::add(std::string_view name, core::TaskHandle task) {
    const std::scoped_lock lock(mutex);
    writes.push_back({.name = name, .task = std::move(task)});
}

std::vector<core::TaskHandle> StoragePlugin::AwayWrites::getTasks() const {
    const std::scoped_lock lock(mutex);
    std::vector<core::TaskHandle> tasks;
    tasks.reserve(writes.size());
    for (const auto& [name, task] : writes) {
        tasks.push_back(task);
    }

    return tasks;
}

void StoragePlugin::AwayWrites::finish() noexcept {
    const std::scoped_lock lock(mutex);
    if (held.isPresent()) {
        std::exchange(held, {}).release();
    }
}

void StoragePlugin::AwayWrites::expire() noexcept {
    const std::scoped_lock lock(mutex);
    if (!held.isPresent()) {
        return;
    }

    std::exchange(held, {}).release();
    std::string pending;
    for (const auto& [name, task] : writes) {
        if (!task.isDone()) {
            pending += pending.empty() ? std::string(name) : ", " + std::string(name);
        }
    }

    if (!pending.empty()) {
        core::Log::warning("The system ended the time of the app in the background before the storage wrote {}, which finish when the app runs again.", pending);
    }
}

} // namespace haylen::plugins
