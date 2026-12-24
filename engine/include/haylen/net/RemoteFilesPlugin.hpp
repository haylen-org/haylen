#pragma once

#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/net/RemoteFiles.hpp"

namespace haylen::net {

// Serves the files of the network: it mounts the file systems of the schemes `http` and `https` in `haylen.io.FileSystems`, so an asset and every read of the files of the app take such an address, and provides the `RemoteFiles` that open them with options of their own, such as the remote sounds of `haylen.audio`. The caches of the files live in the storage of the app, the callbacks of the files that wait for their bytes come at the start of each frame, and the files close when the app stops. A file system of the network answers no listing and no question of whether a file exists, which only an open answers.
class RemoteFilesPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.net.RemoteFiles";

    RemoteFilesPlugin();
    ~RemoteFilesPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // The files of the app, which a job that opens one keeps while it runs, and which close when the app stops.
    [[nodiscard]] const std::shared_ptr<RemoteFiles>& getFiles() const noexcept {
        return files;
    }

  private:
    static constexpr std::string_view kId = "haylen.net.remote-files";

    void update(core::Engine& engine, const core::Plugin::StageContext& stage);

    HaylenObject fileSystemsObject{};
    HaylenObject netObject{};
    std::shared_ptr<RemoteFiles> files;
    HaylenHandle httpFiles{};
    HaylenHandle httpsFiles{};
};

} // namespace haylen::net
