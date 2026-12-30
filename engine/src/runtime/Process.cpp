#include "runtime/Process.hpp"

#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/gpu/DevicesClient.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "runtime/Player.hpp"
#include "runtime/ProcessorCheck.hpp"

namespace haylen::platform {

Process* Process::current = nullptr;

// The runtime provides the services of its capabilities before the plugin joins the process, and the services that every platform provides are checked whole before the process starts.
Process::Process(const Runtime& value) : bridgeHandlers(kernel.getLifetimes().getClient()), screenOpeners(kernel.getLifetimes().getClient()), bundledPackage(value.openBundledPackage), processPlugins(value.configureProcess), windowLaunchReason(value.windowLaunchReason), framePicker(value.pickFrameRate), inputClock(value.inputClock), appVariant(value.appVariant) {
    core::Kernel::Program& program = kernel.getProgram();
    program.createApplication = value.createApplication;
    if (value.builtIns) {
        const std::span<const core::AppPlugins::BuiltIn> linked = value.builtIns();
        program.builtIns.assign(linked.begin(), linked.end());
    }

    if (value.appPlugins) {
        addPlugins(value.appPlugins());
        linkedAppPlugins = program.appPlugins.size();
    }

    if (value.nativeLibraries) {
        value.nativeLibraries(nativeLibraries);
    }

    if (current != nullptr) {
        throw std::logic_error("A process of the player runs already. Start one process at a time.");
    }

    auto plugin = std::make_unique<RuntimePlugin>(value.name, capabilities, kernel.getLifetimes().getClient());
    plugin->provide(systemState);
    plugin->provide(eventQueue);
    plugin->provide(nativeReplies);
    plugin->provide(bridgeHandlers);
    plugin->provide(screenOpeners);
    plugin->provide(streams);
    plugin->provide(covers);
    plugin->provide(dataViews);
    plugin->provide(frameDriver);
    if (value.openNotices) {
        plugin->provide(notices.emplace(value.openNotices));
    }

    value.provide(*plugin);
    checkRequired(*plugin);
    if (!bundledPackage) {
        throw std::invalid_argument("The runtime of a platform needs the function that opens the package that ships with the app. Name it in \"openBundledPackage\".");
    }

    runtimePlugin = std::move(plugin);
    kernel.getServices().set(core::EmbeddingClient::kName, embedding.getObject());
    kernel.getServices().set(gpu::DevicesClient::kName, devices.getObject());
    current = this;
}

void Process::setNoticesFolder(const std::filesystem::path& folder) {
    if (notices) {
        notices->setFolder(folder);
    }
}

void Process::loadPluginLibraries(const std::filesystem::path& list) {
    addPlugins(pluginLibraries.load(list));
}

void Process::stagePluginLibraries(const std::filesystem::path& list) {
    stagedPlugins = pluginLibraries.load(list);
}

void Process::adoptPluginLibraries() {
    if (!stagedPlugins) {
        return;
    }

    std::vector<core::AppPlugins::Entry>& plugins = kernel.getProgram().appPlugins;
    plugins.resize(linkedAppPlugins);
    plugins.insert(plugins.end(), stagedPlugins->begin(), stagedPlugins->end());
    stagedPlugins.reset();
}

void Process::addPlugins(std::span<const core::AppPlugins::Entry> plugins) {
    core::Kernel::Program& program = kernel.getProgram();
    for (const core::AppPlugins::Entry& plugin : plugins) {
        std::vector<core::AppPlugins::Entry>& joined = plugin.scope == core::PluginDefinition::Scope::Process ? program.processPlugins : program.appPlugins;
        joined.push_back(plugin);
    }
}

void Process::configureProcess(core::PluginSet& set) {
    for (const core::AppPlugins::Entry& plugin : kernel.getProgram().processPlugins) {
        set.add(plugin.id, plugin.entry);
        for (const std::string_view service : plugin.chooses) {
            set.choose(service, plugin.id);
        }
    }

    processPlugins(set);
}

void Process::checkRequired(const RuntimePlugin& runtime) {
    if (!runtime.provides(SystemClient::kName) || !runtime.provides(UserDataClient::kName) || !runtime.provides(SystemDisplaysClient::kName)) {
        throw std::invalid_argument("The runtime of a platform needs its system, the folders of its user data and its displays. Provide \"haylen.platform.System\", \"haylen.platform.UserData\" and \"haylen.platform.SystemDisplays\".");
    }
}

// The player ends before the plugins of the process stop, since its app stands on them.
Process::~Process() {
    if (player != nullptr) {
        Player::cleanup();
    }

    kernel.shutdown();
    current = nullptr;
}

// Other threads may report into the process until it exits, so the process of an executable is never destroyed.
std::optional<std::string_view> Process::start(const Runtime& runtime) {
    if (const char* missing = ProcessorCheck::describeMissing(ProcessorCheck::readFeatures())) {
        return missing;
    }

    static_cast<void>(*new Process(runtime));
    return std::nullopt;
}

Process& Process::getCurrent() {
    if (current == nullptr) {
        throw std::logic_error("No process of the player runs. Start the process before its runtime reaches it.");
    }

    return *current;
}

// The plugins of the process may wrap the driver of the engine, so the runtime asks the one that the kernel holds once they started.
FrameDriverClient Process::getFrameDriver() {
    static const HaylenName name = core::Names::intern(FrameDriverClient::kName);
    const std::optional<HaylenObject> object = kernel.getServices().find(name);
    if (!object) {
        throw std::logic_error("The frames of the app start only once the plugins of the process started. Launch the process before its runtime offers frames.");
    }

    return FrameDriverClient(*object);
}

void Process::setPlayer(std::unique_ptr<Player> value) noexcept {
    player = std::move(value);
}

void Process::postEvent(Event event) {
    const std::scoped_lock lock(postedMutex);
    posted.push_back(std::move(event));
}

void Process::postBack() {
    const std::scoped_lock lock(postedMutex);
    ++backPresses;
}

std::vector<Event> Process::takePostedEvents() {
    const std::scoped_lock lock(postedMutex);
    return std::exchange(posted, {});
}

int Process::takeBackPresses() {
    const std::scoped_lock lock(postedMutex);
    return std::exchange(backPresses, 0);
}

} // namespace haylen::platform
