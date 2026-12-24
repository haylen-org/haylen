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

#include "content/BytecodeCompiler.hpp"
#include "content/ReleasePackage.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/lua/Application.hpp"
#include "support/ContentServer.hpp"
#include "support/LuaFixture.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::test {

// An app that runs a protected release on the player with a content server: the required content that the app waits for, the files that download in the background or when the app asks for them, and the updates of its channel, all served by a local server.
class ContentAppFixture : public ::testing::Test {
  public:
    using Files = std::map<std::string, std::vector<std::uint8_t>>;

    // A map of Tiled in the levels that download on demand, its tileset and the image of the tileset, whose color key makes the decoder of the map read it.
    [[nodiscard]] static Files getForest();

  protected:
    ContentAppFixture();

    // The files of the app, whose settings turn the updates that it checks and installs by itself on or off.
    [[nodiscard]] Files makeGame(bool updatesItself = false) const;
    void publish(const Files& files) const;

    // Builds the release of the files of the app and puts its packs on the server, as a developer does for each release that ships.
    void releaseGame();

    // The release of an app on a platform that holds none of its content, such as a web page or a device that cleared its downloads: only the manifests and the app domain.
    [[nodiscard]] std::filesystem::path shipWithoutContent();

    // Makes the server answer every pack with a status, or serve them again with 0.
    void setPacksStatus(int status);

    // Lays out the release the way a platform ships it: what the app needs to start, and nothing that downloads.
    [[nodiscard]] std::filesystem::path ship();

    void run(const std::filesystem::path& folder);
    void stop();
    void run(std::shared_ptr<const io::Package> files);
    bool frameUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout = std::chrono::seconds(20));
    [[nodiscard]] bool hasStarted() const;

    // The text of a global of the app, or nothing while it holds no text.
    [[nodiscard]] std::string getGlobalText(const char* name) const;

    // Changes the plugins of the next run before any of them starts, such as with a plugin that replaces a part of the engine.
    std::function<void(core::PluginSet&)> configurePlugins;
    TemporaryDirectory tree;
    ContentServer server{tree.getPath()};
    ReleaseFixture release{std::make_shared<lua::content::BytecodeCompiler>()};
    Files game;
    TemporaryDirectory shipped;
    TemporaryDirectory storeFolder;
    int ships = 0;
    std::optional<std::uint64_t> storeRoom;
    bool storePersistent = true;
    bool storeRefused = false;
    std::shared_ptr<content::ReleasePackage> package;

    // The player of the release that runs, whose engine the frames of the tests run on directly.
    std::unique_ptr<LuaFixture> app;
    core::Engine* engine = nullptr;
};

} // namespace haylen::test
