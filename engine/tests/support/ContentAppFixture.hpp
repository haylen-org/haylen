#pragma once

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "content/ReleasePackage.hpp"
#include "content/ReleaseStager.hpp"
#include "haylen/content/ModuleCompiler.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/io/Package.hpp"
#include "support/ContentServer.hpp"
#include "support/EngineFixture.hpp"
#include "support/MarkingModuleCompiler.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::test {

// An app that runs a protected release on the player with a content server: the required content that the app waits for, the files that download in the background or when the app asks for them, and the updates of its channel, all served by a local server. The app is a C++ application, which tells when it started, so the tests of the content run without Lua.
class ContentAppFixture : public ::testing::Test {
  public:
    using Files = std::map<std::string, std::vector<std::uint8_t>>;

    // A map of Tiled in the levels that download on demand, its tileset and the image of the tileset, whose color key makes the decoder of the map read it.
    [[nodiscard]] static Files getForest();

  protected:
    explicit ContentAppFixture(std::shared_ptr<const content::ModuleCompiler> compiler = std::make_shared<MarkingModuleCompiler>());

    // The files of the app, whose settings turn the updates that it checks and installs by itself on or off.
    [[nodiscard]] Files makeGame(bool updatesItself = false) const;
    void publish(const Files& files) const;

    // Builds the release of the files of the app and puts its packs on the server, as a developer does for each release that ships.
    void releaseGame();

    // The release of an app on a platform that holds none of its content, such as a web page or a device that cleared its downloads: only the manifests and the app domain.
    [[nodiscard]] std::filesystem::path shipWithoutContent();

    // Lays out the release the way a page serves it, which hands the app the manifests with what every device needs of the app domain from the folder and serves the rest, and returns what the app downloads of it before it starts.
    [[nodiscard]] tools::content::ReleaseStager::Start shipToPage(const std::filesystem::path& folder);

    // Makes the server answer every pack with a status, or serve them again with 0.
    void setPacksStatus(int status);

    // Lays out the release the way a platform ships it: what the app needs to start, and nothing that downloads.
    [[nodiscard]] std::filesystem::path ship();

    // Makes the app one without a server whose expansion is a pack, and lays the app out in the folder `app` of `shipped` and the pack in its folder `packs`, as a store does.
    void shipExpansion();

    void run(const std::filesystem::path& folder);
    void stop();
    void run(std::shared_ptr<const io::Package> files);
    bool frameUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout = std::chrono::seconds(20));
    [[nodiscard]] virtual bool hasStarted() const;

    // Makes the player of the app with the options that hand it the release and the plugins of `configurePlugins`.
    [[nodiscard]] virtual std::unique_ptr<EngineFixture> play(EngineFixture::Options options);

    // Changes the plugins of the next run before any of them starts, such as with a plugin that replaces a part of the engine.
    std::function<void(core::PluginSet&)> configurePlugins;

    // Runs as the C++ application starts, once everything that holds the start arrived.
    std::function<void(core::Engine&)> onStart;
    TemporaryDirectory tree;
    ContentServer server{tree.getPath()};
    ReleaseFixture release;
    Files game;
    TemporaryDirectory shipped;
    TemporaryDirectory storeFolder;
    int ships = 0;
    std::optional<std::uint64_t> storeRoom;
    bool storePersistent = true;
    bool storeRefused = false;

    // The address that a page serves the rest of the release from, empty for an app that holds the release or downloads from its content server.
    std::string remoteAddress;

    // The shader language of the GPU device of the app.
    gpu::Language language = gpu::Language::None;
    std::shared_ptr<content::ReleasePackage> package;

    // The player of the release that runs, whose engine the frames of the tests run on directly.
    std::unique_ptr<EngineFixture> app;
    core::Engine* engine = nullptr;

  private:
    bool started = false;
};

} // namespace haylen::test
