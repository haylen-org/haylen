#include "haylen/net/RemoteFilesPlugin.hpp"

#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/io/FileSystemsClient.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/port/Contract.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "net/RemoteFileSystem.hpp"

namespace haylen::net {

RemoteFilesPlugin::RemoteFilesPlugin() = default;

RemoteFilesPlugin::~RemoteFilesPlugin() = default;

void RemoteFilesPlugin::define(core::PluginDefinition& definition) {
    definition.setId(kId);
    definition.setName("Files of the network");
    definition.provide(*this);
    definition.require(io::FileSystemsClient::kName, fileSystemsObject);
    definition.require(NetPlugin::kService, netObject);
    definition.hook<&RemoteFilesPlugin::update>(core::Stages::kPlatform);
}

// The files send their requests through the HTTP client of the network plugin, so the interceptors of plugins prepare them. A storage that refuses the app has no room for the caches, so the files refuse to open there with the reason. A platform without threads besides the frame thread, such as a page, reads the files only once their bytes arrived.
void RemoteFilesPlugin::start(core::Engine& engine) {
    storage::UserStorage& storage = engine.getStorage();
    const std::string refusal = storage.isAvailable() ? std::string() : std::string("The storage of the app is unavailable, so files of the network have no room for their caches.");
    files = std::make_shared<RemoteFiles>(RemoteFiles::Setup{.jobs = engine.getJobs(), .client = engine.getService<NetPlugin>().getHttp(), .owner = getLifetime(), .folder = refusal.empty() ? storage.getRoot() : std::filesystem::path(), .refusal = refusal, .waits = port::Contract::hasThreads()});
    const io::FileSystemsClient fileSystems(fileSystemsObject);
    httpFiles = fileSystems.add("http", kId, RemoteFileSystem::lend(files), 0);
    httpsFiles = fileSystems.add("https", kId, RemoteFileSystem::lend(files), 0);
}

void RemoteFilesPlugin::update(core::Engine&, const core::Plugin::StageContext&) {
    files->update();
}

void RemoteFilesPlugin::stop(core::Engine&) {
    files->close("The app stopped, so its files of the network closed.");

    // The work that waits for the bytes of a file holds that file, so the last update lets both go.
    files->update();
    const io::FileSystemsClient fileSystems(fileSystemsObject);
    fileSystems.remove(httpsFiles);
    fileSystems.remove(httpFiles);
    files.reset();
}

} // namespace haylen::net
