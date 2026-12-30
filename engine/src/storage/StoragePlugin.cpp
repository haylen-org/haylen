#include "haylen/storage/StoragePlugin.hpp"
#include "haylen/core/Owners.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/io/FileSystemsClient.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "haylen/storage/CloudSavesClient.hpp"
#include "haylen/storage/FileCodecClient.hpp"
#include "haylen/storage/FilesClient.hpp"
#include "haylen/storage/PreferencesClient.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/storage/SaveBackendsClient.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"
#include "haylen/storage/SharedContainerClient.hpp"
#include "haylen/storage/SharedStorageError.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "storage/AppGroup.hpp"
#include "storage/CloudSavesService.hpp"
#include "storage/FilesService.hpp"
#include "storage/PreferencesService.hpp"
#include "storage/ResumeStoreService.hpp"
#include "storage/SaveSlotsService.hpp"
#include "storage/SettingsSectionsService.hpp"
#include "storage/StorageFileSystem.hpp"

namespace haylen::storage {

StoragePlugin::StoragePlugin() : preferencesService(std::make_unique<PreferencesService>()), filesService(std::make_unique<FilesService>()), slotsService(std::make_unique<SaveSlotsService>()), cloudService(std::make_unique<CloudSavesService>()), sections(std::make_unique<SettingsSectionsService>()), resume(std::make_unique<ResumeStoreService>()), saveBackends(std::make_unique<CloudSaves::Backends>("save backend", "cloud.saves", SaveBackendsClient::kName)) {}

StoragePlugin::~StoragePlugin() = default;

void StoragePlugin::define(core::PluginDefinition& definition) {
    definition.setId(kId);
    definition.setName("Storage");
    definition.provide(*this);
    definition.provide(FilesClient::kName, filesService->getObject());
    definition.provide(SaveSlotsClient::kName, slotsService->getObject());
    definition.provide(CloudSavesClient::kName, cloudService->getObject());
    definition.provide(PreferencesClient::kName, preferencesService->getObject());
    definition.provide(SettingsSectionsClient::kName, sections->getObject());
    definition.provide(ResumeStoreClient::kName, resume->getObject());
    definition.provide(SaveBackendsClient::kName, saveBackends->getObject());
    definition.require(platform::BackgroundHoldsClient::kName, holdsObject, core::PluginDefinition::Need::Optional);
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(platform::UserDataClient::kName, userDataObject);
    definition.require(SharedContainerClient::kName, sharedContainerObject, core::PluginDefinition::Need::Optional);
    definition.require(FileCodecClient::kName, codecObject, core::PluginDefinition::Need::Optional);
    definition.require(io::FileSystemsClient::kName, fileSystemsObject);
    definition.readSection(kSection);
}

void StoragePlugin::readSection(const core::Engine& engine) {
    const core::AppConfig& config = engine.getConfig();
    const auto section = config.sections.find(kSection);
    if (section == config.sections.end()) {
        return;
    }

    const core::JsonReader storage = core::JsonReader::fromSection(section->second, "haylen.json", kSection);
    storage.requireObject(kSectionKeys);
    const std::optional<core::JsonReader> groups = storage.find("appGroups");
    if (!groups) {
        return;
    }

    groups->requireList();
    for (std::size_t index = 0; index < groups->size(); ++index) {
        std::string group = groups->item(index).readText();
        AppGroup::check(group);
        if (std::ranges::find(appGroups, group) != appGroups.end()) {
            throw std::invalid_argument("The app group \"" + group + "\" appears twice in \"storage.appGroups\" of \"haylen.json\". List each group once.");
        }

        appGroups.push_back(std::move(group));
    }
}

void StoragePlugin::start(core::Engine& engine) {
    running = &engine;
    readSection(engine);
    owner = core::LifetimesClient(lifetimesObject).create({});
    engine.getStorage().setCodec(FileCodecClient(codecObject));
    io::FileSystemsClient(fileSystemsObject).add(StorageFileSystem::kScheme, kId, StorageFileSystem::lend(engine.getStorage()), owner);
    saveSlots = std::make_unique<SaveSlots>(engine.getStorage());
    filesService->start(engine.getStorage(), core::Owners(engine.getKernel()));
    slotsService->start(*saveSlots, core::Owners(engine.getKernel()));
    saveBackends->start(core::LifetimesClient(lifetimesObject));
    cloudSaves = std::make_unique<CloudSaves>(engine.getJobs(), engine.getStorage(), *saveSlots, *saveBackends);
    cloudService->start(*cloudSaves, *saveSlots, core::Owners(engine.getKernel()));
    preferences = std::make_unique<Preferences>(engine.getStorage());
    sections->start(core::LifetimesClient(lifetimesObject), *preferences);
    preferencesService->start(*preferences);
    resume->start(engine.getStorage());
    available = engine.getStorage().isAvailable();
    if (!available) {
        return;
    }

    try {
        preferences->load();
    } catch (const std::exception& error) {
        const std::string_view next = preferences->isUnread() ? "each save reads the file again first and adds what changed to it" : "the next save replaces the file";
        core::Log::warning("{} The app starts with default preferences, and {}.", core::ExceptionText::describe(error), next);
    }

    try {
        resume->load();
    } catch (const std::exception& error) {
        core::Log::warning("{}", core::ExceptionText::describe(error));
    }

    // The plugin hears the app going to the background after the listeners of the app, so what they changed is saved with the rest, and it hears the app coming back after them too.
    core::EventBus& events = engine.getEvents();
    const core::EventBus::Options last{.priority = core::EventBus::kAfterApp};
    listeners.add(events.on<core::Engine::AppBackground>([this, &engine](const core::Engine::AppBackground&, core::EventBus::Event&) { keepAway(engine); }, last));
    listeners.add(events.on<core::Engine::AppActive>([this](const core::Engine::AppActive&, core::EventBus::Event&) { comeBack(); }, last));
    listeners.add(events.on<core::Engine::AppInactive>([this](const core::Engine::AppInactive&, core::EventBus::Event&) { comeBack(); }, last));
}

UserStorage::Done<void> StoragePlugin::reporting() {
    // clang-format off
    return [](const core::Result<void>& result) {
        if (!result.isOk()) {
            core::Log::error("The storage could not write what the app keeps in the background: {}", result.getFailure().message);
        }
    };
    // clang-format on
}

// The writes join the other operations of the user storage, so each one follows what the app queued before it, the commit of the files comes last, since a platform may end an app in the background without warning, and the hold ends in a task of the I/O pool after them, since the system may halt the frames of an app in the background before it answers.
std::shared_ptr<StoragePlugin::AwayWrites> StoragePlugin::writeAway(core::Engine& engine, bool keepResume) {
    auto writes = std::make_shared<AwayWrites>();
    writes->hold(platform::BackgroundHoldsClient(holdsObject), owner, writes);
    if (preferences->isDirty()) {
        writes->add(std::string(kPreferences), preferences->saveAsync(reporting()));
    }

    for (ResumeStoreService::Write& write : resume->writeAll(keepResume, reporting())) {
        writes->add(std::move(write.name), std::move(write.task));
    }

    writes->add(std::string(kFiles), engine.getStorage().queue([] {}, reporting(), UserStorage::Durability::Durable, {}));
    for (const auto& [group, storage] : sharedStorages) {
        writes->add("the files of the app group \"" + group + "\"", storage->queue([] {}, reporting(), UserStorage::Durability::Durable, {}));
    }

    const std::vector<core::TaskHandle> tasks = writes->getTasks();
    std::ignore = engine.getJobs().schedule([writes] { writes->finish(); }, {.after = tasks, .pool = core::JobSystem::Pool::Io});
    return writes;
}

void StoragePlugin::keepAway(core::Engine& engine) {
    away = true;
    std::ignore = writeAway(engine, true);
}

// An app that loses the focus in the foreground never went away, so only a return from the background removes the resume state.
void StoragePlugin::comeBack() {
    if (!away) {
        return;
    }

    away = false;
    std::ignore = resume->writeAll(false, reporting());
}

// The user storage ends with the engine, so the stop waits for every operation that the app queued and for the last writes, and then ends their hold, since the job system may drop the task that would end it, and the owner of the holds. The resume state outlives a restart, such as one after a change of the code, and a normal stop drops it.
void StoragePlugin::stop(core::Engine& engine) {
    listeners.clear();
    sections->stop();
    saveBackends->stop();
    std::shared_ptr<AwayWrites> writes;
    if (preferences && available) {
        writes = writeAway(engine, engine.isRestartRequested());
    }

    core::FailureList failures;
    failures.add(engine.getStorage().drain());
    for (const auto& [group, storage] : sharedStorages) {
        failures.add(storage->drain());
    }

    if (writes) {
        writes->finish();
    }

    filesService->stop();
    slotsService->stop();
    cloudService->stop();
    engine.getStorage().setCodec({});
    sharedStorages.clear();
    appGroups.clear();
    running = nullptr;

    core::LifetimesClient(lifetimesObject).end(std::exchange(owner, 0));

    failures.raise();
}

SaveSlots& StoragePlugin::getSaveSlots() {
    if (!saveSlots) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *saveSlots;
}

CloudSaves& StoragePlugin::getCloudSaves() {
    if (!cloudSaves) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *cloudSaves;
}

Preferences& StoragePlugin::getPreferences() {
    if (!preferences) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *preferences;
}

std::span<const std::string> StoragePlugin::getAppGroups() const noexcept {
    return appGroups;
}

// A group opens once and keeps its storage until the plugin stops, so every caller of a group shares the order of its operations.
UserStorage& StoragePlugin::getSharedStorage(std::string_view group) {
    if (running == nullptr) {
        throw std::logic_error("The storage plugin has not started.");
    }

    if (const auto found = sharedStorages.find(group); found != sharedStorages.end()) {
        return *found->second;
    }

    AppGroup::check(group);
    if (std::ranges::find(appGroups, group) == appGroups.end()) {
        throw std::invalid_argument("The app group \"" + std::string(group) + "\" is not in \"storage.appGroups\" of \"haylen.json\". Add it there, so every platform gives the app its folder.");
    }

    const SharedContainerClient container(sharedContainerObject);
    std::string folder;
    try {
        const platform::Answer access = container.getAccess(group);
        if (access.state == platform::AnswerState::Unsupported) {
            throw SharedStorageError(access);
        }

        folder = std::string(container.getFolder(group));
    } catch (const core::ContractError& error) {
        throw std::runtime_error(error.what());
    }

    const platform::UserDataClient userData(userDataObject);
    const std::filesystem::path path(std::u8string(folder.begin(), folder.end()));
    auto storage = std::make_unique<UserStorage>(running->getJobs(), path, [userData] { userData.persist(); });
    UserStorage& opened = *storage;
    sharedStorages.emplace(std::string(group), std::move(storage));
    return opened;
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

void StoragePlugin::AwayWrites::add(std::string name, core::TaskHandle task) {
    const std::scoped_lock lock(mutex);
    writes.push_back({.name = std::move(name), .task = std::move(task)});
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
            pending += pending.empty() ? name : ", " + name;
        }
    }

    if (!pending.empty()) {
        core::Log::warning("The system ended the time of the app in the background before the storage wrote {}, which finish when the app runs again.", pending);
    }
}

} // namespace haylen::storage
