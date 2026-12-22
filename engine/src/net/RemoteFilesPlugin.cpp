#include "haylen/net/RemoteFilesPlugin.hpp"

#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/io/FileSystemsClient.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/platform/NetworkClient.hpp"
#include "haylen/port/Contract.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "net/RemoteFileSystem.hpp"

namespace haylen::net {

RemoteFilesPlugin::RemoteFilesPlugin() = default;

RemoteFilesPlugin::~RemoteFilesPlugin() = default;

void RemoteFilesPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net.remote-files");
    definition.setName("Files of the network");
    definition.provide(*this);
    definition.require(io::FileSystemsClient::kName, fileSystemsObject);
    definition.require(platform::NetworkClient::kName, networkObject, core::PluginDefinition::Need::Optional);
}

// A platform whose app runs on one thread cannot wait for the network while a decoder reads, and a storage that refuses the app has no room for the caches, so the files refuse to open there with the reason.
void RemoteFilesPlugin::start(core::Engine& engine) {
    const platform::NetworkClient network(networkObject);
    client = std::make_unique<HttpClient>(engine.getJobs(), network.isPresent() ? std::string(network.getRequirement()) : std::string());
    storage::UserStorage& storage = engine.getStorage();
    std::string refusal;
    if (!port::Contract::hasThreads()) {
        refusal = "This platform runs the app on one thread, which cannot wait for the network while a decoder reads, so files of the network do not open. Play audio of the network through the media player of the platform, which a plugin brings.";
    } else if (!storage.isAvailable()) {
        refusal = "The storage of the app is unavailable, so files of the network have no room for their caches.";
    }

    files = std::make_shared<RemoteFiles>(RemoteFiles::Setup{.jobs = engine.getJobs(), .client = *client, .owner = getLifetime(), .folder = refusal.empty() ? storage.getRoot() : std::filesystem::path(), .refusal = refusal});
    const io::FileSystemsClient fileSystems(fileSystemsObject);
    httpFiles = fileSystems.add("http", RemoteFileSystem::lend(files), 0);
    httpsFiles = fileSystems.add("https", RemoteFileSystem::lend(files), 0);
}

void RemoteFilesPlugin::stop(core::Engine&) {
    files->close("The app stopped, so its files of the network closed.");
    const io::FileSystemsClient fileSystems(fileSystemsObject);
    fileSystems.remove(httpsFiles);
    fileSystems.remove(httpFiles);
    files.reset();
    client.reset();
}

} // namespace haylen::net
